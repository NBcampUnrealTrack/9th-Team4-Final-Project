// Copyright Epic Games, Inc. All Rights Reserved.

#include "NF_MatchmakingSubsystem.h"
#include "Core/Match/NF_LocalMatchRules.h"
#include "Core/Match/NF_LocalMatchLobbyGameMode.h"
#include "Core/Match/NF_MatchGameSession.h"
#include "Core/Match/NF_SteamServerBrowser.h"
#include "Core/Match/NF_ServerDirectory.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/PackageName.h"
#include "UObject/SoftObjectPath.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/NetworkVersion.h"
#include "Core/Gamemodes/NF_GameState.h"
#include "GameFramework/PlayerController.h"

#include "Engine/LocalPlayer.h"
#include "Engine/Engine.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/PendingNetGame.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/UObjectGlobals.h"
#include "Project_NF.h"
#include "OnlineSubsystem.h"
#include "OnlineSessionSettings.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSubsystemUtils.h"
#include "steam/steam_api.h"

namespace
{
	const FName MatchSessionName = NAME_GameSession;
	const FName PartySessionName(TEXT("NFPartySession"));
	const FName PartyIdKey(TEXT("NF_PARTY_ID"));
	const FName PartyLeaderKey(TEXT("NF_PARTY_LEADER"));
	const FName MatchmakingSessionKey(TEXT("NF_MATCHMAKING"));
	const FName LobbyKindKey(TEXT("NF_LOBBY_KIND"));
	const FName MatchQueueIdKey(TEXT("NF_QUEUE_ID"));
	const FName MatchRulesVersionKey(TEXT("NF_RULES_VERSION"));
	const ANSICHAR* MemberPartyIdKey = "NF_PARTY_ID";
	const ANSICHAR* MemberPartyLeaderKey = "NF_PARTY_LEADER";
	const ANSICHAR* MemberQueueStartKey = "NF_QUEUE_START_UTC";
	const ANSICHAR* MemberCanceledPartyKey = "NF_CANCELED_PARTY_ID";
	const ANSICHAR* LobbyPartyCanceledKey = "NF_CANCELED_PARTY_ID";
	const ANSICHAR* LobbyMatchStateKey = "NF_MATCH_STATE";
	const ANSICHAR* LobbyMatchTeamsKey = "NF_MATCH_TEAMS";
	const ANSICHAR* LobbyServerAddressKey = "NF_SERVER_ADDRESS";
	// 방장이 몇 번째 서버 시도를 게시했는지. 같은 주소를 다시 시도할 때도 새 시도로 구분한다.
	const ANSICHAR* LobbyServerAttemptKey = "NF_SERVER_ATTEMPT";
	// 방장이 1초마다 게시하는 현재 로비 인원. 다른 클라이언트가 검색 결과에서 실제 인원을 알 수 있게 한다.
	const ANSICHAR* LobbyMemberCountKey = "NF_MEMBER_COUNT";
	// 이전 로비 검색이 Steam에서 아직 끝나지 않아 새 검색을 미룰 때 다시 확인하는 간격(초).
	constexpr float LobbySearchBusyRetrySeconds = 0.5f;
	// 모든 서버가 사용 중이면 처음 주소부터 다시 시도하기 전에 쉬는 시간.
	constexpr double AllServersBusyRetrySeconds = 5.0;
	// 접속을 시도한 서버에서 패킷이 하나도 오지 않으면 이 시간 뒤 다음 서버로 넘어간다(꺼짐·재시작 중).
	constexpr double ServerNoResponseSeconds = 20.0;
	// 로비를 새로 만들기 전에 다시 검색하는 횟수와 간격. Steam은 새 로비가 검색에 잡히기까지 몇 초 걸리므로
	// 거의 동시에 누른 사람끼리 각자 로비를 만들지 않도록 몇 초 동안 더 찾아본다.
	constexpr int32 MaxLobbySearchRetries = 4;
	constexpr float LobbySearchRetryMinSeconds = 0.8f;
	constexpr float LobbySearchRetryMaxSeconds = 1.8f;
	// 대기 중 다른 로비로 합칠 수 있는지 검색하는 간격(초). 모두 같은 순간에 검색하지 않도록 범위 안에서 랜덤.
	constexpr double LobbyMergeSearchMinSeconds = 2.5;
	constexpr double LobbyMergeSearchMaxSeconds = 4.0;

	// Only an endpoint is accepted, never map URLs, travel options or console commands.
	bool IsServerEndpoint(const FString& Address)
	{
		FString Host, Port;
		if (!Address.Split(TEXT(":"), &Host, &Port) || Host.IsEmpty() || !Port.IsNumeric()) return false;
		for (TCHAR C : Host)
		{
			if (!FChar::IsAlnum(C) && C != TEXT('.') && C != TEXT('-')) return false;
		}
		return Port.Len() <= 5 && FCString::Atoi(*Port) > 0 && FCString::Atoi(*Port) <= 65535;
	}

	// -NFServerAddress= 는 이 클라이언트가 서버 PC에 닿는 IP만 바꾼다. 포트는 로비가 고른 서버(7777/7778 등)를 따른다.
	FString ApplyLocalServerHost(const FString& PublishedAddress, const FString& LocalOverride)
	{
		FString LocalHost = LocalOverride;
		LocalOverride.Split(TEXT(":"), &LocalHost, nullptr);
		FString PublishedHost, PublishedPort;
		if (LocalHost.IsEmpty() || !PublishedAddress.Split(TEXT(":"), &PublishedHost, &PublishedPort)) return PublishedAddress;
		return LocalHost + TEXT(":") + PublishedPort;
	}

	// -NFLocalMatchAddress= / 로컬 로비 테스트용 4인 개인전 규칙. 정식 큐와 섞이지 않도록 QueueId를 따로 둔다.
	FNFMatchQueueDefinition MakeLocalTestQueueDefinition()
	{
		FNFMatchQueueDefinition Definition;
		Definition.QueueId = FName(TEXT("local_test"));
		Definition.DisplayName = FText::FromString(TEXT("Local Test"));
		Definition.PlayersPerTeam = 1;
		Definition.TeamCount = NF_LocalMatchRules::PlayerCount;
		Definition.PlayerCount = NF_LocalMatchRules::PlayerCount;
		Definition.MaxPartySize = 1;
		return Definition;
	}

	void ReadServerAddressList(const TCHAR* Key, TArray<FString>& OutAddresses)
	{
		OutAddresses.Reset();
		GConfig->GetArray(TEXT("NF.Matchmaking"), Key, OutAddresses, GGameIni);
		OutAddresses.RemoveAll([](const FString& Address) { return !IsServerEndpoint(Address); });
	}
	const ANSICHAR* LobbyQueueIdKey = "NF_QUEUE_ID";

	uint64 GetSteamLobbyId(IOnlineSessionPtr Sessions, FName SessionName)
	{
		const FNamedOnlineSession* NamedSession = Sessions.IsValid() ? Sessions->GetNamedSession(SessionName) : nullptr;
		return NamedSession ? FCString::Strtoui64(*NamedSession->GetSessionIdStr(), nullptr, 10) : 0;
	}

	// The Steam OSS parses every lobby-level key of a search result as "<Name>_<type>" and rejects the whole
	// lobby when any key lacks a known type suffix. Raw keys such as "NF_MATCH_STATE" therefore made every
	// other client's lobby unjoinable (each client created its own lobby). Store our direct lobby data as
	// "<Key>_RAW_s": parseable as a string setting, and distinct from the OSS-owned "<Key>_s" so that
	// UpdateSession cannot overwrite values written here.
	bool SetSteamLobbyData(uint64 LobbyId, const ANSICHAR* Key, const FString& Value)
	{
		if (LobbyId == 0 || !SteamMatchmaking()) return false;
		const FString SteamKey = FString(ANSI_TO_TCHAR(Key)) + TEXT("_RAW_s");
		return SteamMatchmaking()->SetLobbyData(CSteamID(LobbyId), TCHAR_TO_UTF8(*SteamKey), TCHAR_TO_UTF8(*Value));
	}

	FString GetSteamLobbyData(uint64 LobbyId, const ANSICHAR* Key)
	{
		if (LobbyId == 0 || !SteamMatchmaking()) return FString();
		const FString SteamKey = FString(ANSI_TO_TCHAR(Key)) + TEXT("_RAW_s");
		const char* Value = SteamMatchmaking()->GetLobbyData(CSteamID(LobbyId), TCHAR_TO_UTF8(*SteamKey));
		return Value ? UTF8_TO_TCHAR(Value) : FString();
	}

	FString GetSteamLobbyMemberData(uint64 LobbyId, uint64 MemberId, const ANSICHAR* Key)
	{
		if (LobbyId == 0 || MemberId == 0 || !SteamMatchmaking()) return FString();
		const char* Value = SteamMatchmaking()->GetLobbyMemberData(CSteamID(LobbyId), CSteamID(MemberId), Key);
		return Value ? UTF8_TO_TCHAR(Value) : FString();
	}

	// 검색 결과의 NumOpenPublicConnections는 로비를 만들 때 로비 데이터에 기록된 값이라 대기 중에는 갱신되지 않는다
	// (모든 로비가 늘 1명으로 보인다). 방장이 게시한 실제 인원을 쓰고, 아직 없으면(이전 버전 로비) 엔진 값으로 대신한다.
	int32 GetSearchResultMemberCount(const FOnlineSessionSearchResult& Result)
	{
		const uint64 LobbyId = FCString::Strtoui64(*Result.GetSessionIdStr(), nullptr, 10);
		const FString Published = GetSteamLobbyData(LobbyId, LobbyMemberCountKey);
		if (!Published.IsEmpty() && Published.IsNumeric())
		{
			return FCString::Atoi(*Published);
		}
		return Result.Session.SessionSettings.NumPublicConnections - Result.Session.NumOpenPublicConnections;
	}

	bool IsSearchRunning(const TSharedPtr<FOnlineSessionSearch>& Search)
	{
		return Search.IsValid() && Search->SearchState == EOnlineAsyncTaskState::InProgress;
	}

	FString SerializeTeams(const TArray<FNFMatchTeamAssignment>& Teams)
	{
		TArray<FString> SerializedTeams;
		for (const FNFMatchTeamAssignment& Team : Teams)
		{
			TArray<FString> Members;
			for (const FNFQueuedPlayer& Player : Team.Players)
			{
				Members.Add(FString::Printf(TEXT("%s,%s,%s"), *Player.PlayerId, *Player.PartyId, *Player.PartyLeaderId));
			}
			SerializedTeams.Add(FString::Join(Members, TEXT(";")));
		}
		return FString::Join(SerializedTeams, TEXT("|"));
	}

	bool DeserializeTeams(const FString& Value, const FNFMatchQueueDefinition& Definition, TArray<FNFMatchTeamAssignment>& OutTeams)
	{
		OutTeams.Reset();
		TArray<FString> SerializedTeams;
		Value.ParseIntoArray(SerializedTeams, TEXT("|"), false);
		if (!NF_IsValidMatchQueueDefinition(Definition) || SerializedTeams.Num() != Definition.TeamCount) return false;
		TArray<FNFQueuedPlayer> AllPlayers;
		for (const FString& SerializedTeam : SerializedTeams)
		{
			FNFMatchTeamAssignment& Team = OutTeams.AddDefaulted_GetRef();
			TArray<FString> SerializedMembers;
			SerializedTeam.ParseIntoArray(SerializedMembers, TEXT(";"), false);
			if (SerializedMembers.Num() != Definition.PlayersPerTeam) return false;
			for (const FString& SerializedMember : SerializedMembers)
			{
				TArray<FString> Fields;
				SerializedMember.ParseIntoArray(Fields, TEXT(","), false);
				if (Fields.Num() != 3) return false;
				FNFQueuedPlayer& Player = Team.Players.AddDefaulted_GetRef();
				Player.PlayerId = Fields[0];
				Player.PartyId = Fields[1];
				Player.PartyLeaderId = Fields[2];
				AllPlayers.Add(Player);
			}
		}
		TArray<FNFMatchTeamAssignment> ValidatedTeams;
		if (!NF_AssignMatchTeams(Definition, AllPlayers, ValidatedTeams))
		{
			OutTeams.Reset();
			return false;
		}
		// Validate party members have not been split across the published teams.
		TMap<FString, int32> PartyTeams;
		for (int32 TeamIndex = 0; TeamIndex < OutTeams.Num(); ++TeamIndex)
		{
			for (const FNFQueuedPlayer& Player : OutTeams[TeamIndex].Players)
			{
				if (const int32* ExistingTeam = PartyTeams.Find(Player.PartyId))
				{
					if (*ExistingTeam != TeamIndex) return false;
				}
				else
				{
					PartyTeams.Add(Player.PartyId, TeamIndex);
				}
			}
		}
		return true;
	}
}

void UNF_MatchmakingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// ini value = shared address published to the lobby (normally the public IP).
	// -NFServerAddress= = this client's own route to the same server (e.g. LAN IP next to the server);
	// it is used only for this client's travel and is never published to other members.
	GConfig->GetString(TEXT("NF.Matchmaking"), TEXT("DedicatedServerAddress"), ConfiguredServerAddress, GGameIni);
	FParse::Value(FCommandLine::Get(), TEXT("NFServerAddress="), LocalOverrideServerAddress);
	if (ConfiguredServerAddress.IsEmpty())
	{
		// No shared address packaged: fall back to publishing the explicit one, as before.
		ConfiguredServerAddress = LocalOverrideServerAddress;
	}
	ServerHandoffTicker = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &ThisClass::TickServerHandoff), 0.5f);
	if (GEngine)
	{
		HandoffNetworkFailureHandle = GEngine->OnNetworkFailure().AddWeakLambda(this,
			[this](UWorld* FailedWorld, UNetDriver*, ENetworkFailure::Type FailureType, const FString& Error)
			{
				// 버전이 달라 거절된 접속은 다음 서버로 넘기지 않는다(어느 서버든 같은 결과). 타이틀에서 종료한다.
				if (FailureType == ENetworkFailure::OutdatedClient || FailureType == ENetworkFailure::OutdatedServer)
				{
					HandleVersionMismatch(Error);
					return;
				}
				HandleServerConnectFailure(FailedWorld, Error,
					FailureType == ENetworkFailure::PendingConnectionFailure || FailureType == ENetworkFailure::ConnectionTimeout);
			});
		HandoffTravelFailureHandle = GEngine->OnTravelFailure().AddWeakLambda(this,
			[this](UWorld* FailedWorld, ETravelFailure::Type FailureType, const FString& Error)
			{
				HandleServerConnectFailure(FailedWorld, Error, FailureType == ETravelFailure::PendingNetGameCreateFailure);
			});
	}
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(
		this, &ThisClass::HandlePostLoadMap);

	// 로비와 서버 GameMode가 같은 QueueId·정원·팀 구성·파티 제한을 읽도록 공용 규칙으로 등록한다. 기본 선택은 standard_8.
	const FNFMatchQueueDefinition StandardDefinition;
	RegisterMatchQueueDefinition(StandardDefinition);
	RegisterMatchQueueDefinition(NF_MatchRules::MakeDuo2v2Definition());
	RegisterMatchQueueDefinition(NF_MatchRules::MakeDuel1v1Definition());
	ActiveQueueDefinition = StandardDefinition;
	FString LocalMatchAddress;
	if (FParse::Value(FCommandLine::Get(), TEXT("NFLocalMatchAddress="), LocalMatchAddress))
	{
		// 로컬 테스트는 별도 큐로 선택만 바꾼다. 정식 큐(standard_8)의 규칙은 덮어쓰지 않는다.
		ActiveQueueDefinition = MakeLocalTestQueueDefinition();
		RegisterMatchQueueDefinition(ActiveQueueDefinition);
	}
	LoadServerAddressesByQueue();
	GConfig->GetBool(TEXT("NF.Matchmaking"), TEXT("bUseSteamServerBrowser"), bUseSteamServerBrowser, GGameIni);
	GConfig->GetDouble(TEXT("NF.Matchmaking"), TEXT("SteamServerSearchSeconds"), SteamServerSearchSeconds, GGameIni);
	GConfig->GetDouble(TEXT("NF.Matchmaking"), TEXT("SteamServerRetrySeconds"), SteamServerRetrySeconds, GGameIni);
	if (IOnlineSubsystem* OnlineSubsystem = Online::GetSubsystem(GetWorld()))
	{
		SessionInterface = OnlineSubsystem->GetSessionInterface();
	}
	if (SessionInterface.IsValid())
	{
		SessionParticipantJoinedHandle = SessionInterface->AddOnSessionParticipantJoinedDelegate_Handle(
			FOnSessionParticipantJoinedDelegate::CreateUObject(this, &ThisClass::HandleLobbyMemberJoined));
		SessionParticipantLeftHandle = SessionInterface->AddOnSessionParticipantLeftDelegate_Handle(
			FOnSessionParticipantLeftDelegate::CreateUObject(this, &ThisClass::HandleLobbyMemberLeft));
		SessionFailureHandle = SessionInterface->AddOnSessionFailureDelegate_Handle(
			FOnSessionFailureDelegate::CreateUObject(this, &ThisClass::HandleSessionFailure));
		SessionUserInviteAcceptedHandle = SessionInterface->AddOnSessionUserInviteAcceptedDelegate_Handle(
			FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &ThisClass::HandleSessionInviteAccepted));
	}
}

void UNF_MatchmakingSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(ServerHandoffTicker);
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(HandoffNetworkFailureHandle);
		GEngine->OnTravelFailure().Remove(HandoffTravelFailureHandle);
	}
	FTSTicker::GetCoreTicker().RemoveTicker(CompletionCleanupTicker);
	if (PostLoadMapHandle.IsValid())
	{
		FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
		PostLoadMapHandle.Reset();
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(QueueTimeoutTimerHandle);
		World->GetTimerManager().ClearTimer(LobbyRefreshTimerHandle);
		World->GetTimerManager().ClearTimer(PartyRefreshTimerHandle);
		World->GetTimerManager().ClearTimer(LobbySearchRetryTimerHandle);
	}
	ResetLobbyMergeState();
	ResetServerCandidates();
	SteamServerBrowser.Reset();
	ServerDirectoryQuery.Reset();
	CleanupSession();
	Super::Deinitialize();
}

void UNF_MatchmakingSubsystem::HandlePostLoadMap(UWorld* LoadedWorld)
{
	if (!LoadedWorld)
	{
		return;
	}

	const FString MapPackageName = LoadedWorld->GetOutermost()->GetName();
	FString LocalMatchAddress;
	if (FParse::Value(FCommandLine::Get(), TEXT("NFLocalMatchAddress="), LocalMatchAddress)
		&& (MatchState == ENFMatchState::ServerConnecting || MatchState == ENFMatchState::LobbyWaiting))
	{
		if (MapPackageName.Contains(TEXT("/Engine/Maps/Entry")))
		{
			SetMatchState(ENFMatchState::Ended);
		}
		else if (UWorld::RemovePIEPrefix(MapPackageName) == (LocalMatchMapPackageName.IsEmpty()
			? FString(NF_LocalMatchRules::DefaultMatchMapPackage) : LocalMatchMapPackageName))
		{
			SetMatchState(ENFMatchState::InProgress);
		}
	}
	UE_LOG(LogProject_NF, Warning,
		TEXT("[MapDiag] Loaded map: Package=%s World=%s NetMode=%d"),
		*MapPackageName,
		*LoadedWorld->GetMapName(),
		static_cast<int32>(LoadedWorld->GetNetMode()));
}

bool UNF_MatchmakingSubsystem::CreateParty(const FString& LeaderId, FString& OutPartyId)
{
	if (bCompletionCleanupPending || bCompletionCleanupFailed) return false;
	const FString LocalPlayerId = MakeLocalPlayerId();
	if (!SessionInterface.IsValid() || LocalPlayerId.IsEmpty() || (!LeaderId.IsEmpty() && LeaderId != LocalPlayerId) || PlayerToParty.Contains(LocalPlayerId) || (MatchState != ENFMatchState::Ended && MatchState != ENFMatchState::Canceled) || SessionInterface->GetNamedSession(PartySessionName))
	{
		return false;
	}

	bCompletionHandled = false;
	FPartyRecord Party;
	Party.PartyId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	Party.LeaderId = LocalPlayerId;
	Party.Members.Add(LocalPlayerId);
	OutPartyId = Party.PartyId;
	PlayerToParty.Add(LocalPlayerId, Party.PartyId);
	PlayerPartyId.Add(LocalPlayerId, Party.PartyId);
	PlayerPartyLeaderId.Add(LocalPlayerId, LocalPlayerId);
	Parties.Add(Party.PartyId, MoveTemp(Party));
	LocalPartyId = OutPartyId;

	FOnlineSessionSettings PartySettings;
	PartySettings.NumPublicConnections = NF_MatchRules::MaxPartySize;
	PartySettings.bShouldAdvertise = true;
	PartySettings.bAllowJoinInProgress = true;
	PartySettings.bAllowJoinViaPresence = true;
	PartySettings.bAllowJoinViaPresenceFriendsOnly = true;
	PartySettings.bUsesPresence = true;
	PartySettings.bAllowInvites = true;
	PartySettings.bUseLobbiesIfAvailable = true;
	PartySettings.Set(LobbyKindKey, FString(TEXT("Party")), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	PartySettings.Set(PartyIdKey, LocalPartyId, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	PartySettings.Set(PartyLeaderKey, LocalPlayerId, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	CreateSessionCompleteHandle = SessionInterface->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateUObject(this, &ThisClass::HandleCreateSessionComplete));
	if (!SessionInterface->CreateSession(0, PartySessionName, PartySettings))
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
		Parties.Remove(LocalPartyId);
		PlayerToParty.Remove(LocalPlayerId);
		LocalPartyId.Reset();
		return false;
	}
	return true;
}

bool UNF_MatchmakingSubsystem::JoinParty(const FString& PartyId, const FString& PlayerId)
{
	if (bCompletionCleanupPending || bCompletionCleanupFailed) return false;
	const FString LocalPlayerId = MakeLocalPlayerId();
	if (!SessionInterface.IsValid() || PartyId.IsEmpty() || LocalPlayerId.IsEmpty() || (!PlayerId.IsEmpty() && PlayerId != LocalPlayerId) || PlayerToParty.Contains(LocalPlayerId) || (MatchState != ENFMatchState::Ended && MatchState != ENFMatchState::Canceled) || SessionInterface->GetNamedSession(PartySessionName)
		|| FindSessionsCompleteHandle.IsValid() || IsLobbySearchInFlight())
	{
		return false;
	}
	bCompletionHandled = false;
	PendingPartyId = PartyId;
	SessionSearch = MakeShared<FOnlineSessionSearch>();
	SessionSearch->bIsLanQuery = false;
	SessionSearch->MaxSearchResults = 50;
	// Without SEARCH_LOBBIES the Steam OSS queries dedicated game servers instead of lobbies.
	SessionSearch->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
	SessionSearch->QuerySettings.Set(LobbyKindKey, FString(TEXT("Party")), EOnlineComparisonOp::Equals);
	SessionSearch->QuerySettings.Set(PartyIdKey, PartyId, EOnlineComparisonOp::Equals);
	FindSessionsCompleteHandle = SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateUObject(this, &ThisClass::HandleFindSessionsComplete));
	if (!SessionInterface->FindSessions(0, SessionSearch.ToSharedRef()))
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
		SessionSearch.Reset();
		PendingPartyId.Reset();
		return false;
	}
	return true;
}

bool UNF_MatchmakingSubsystem::InviteFriendToParty(const FString& FriendSteamId)
{
	const FPartyRecord* Party = Parties.Find(LocalPartyId);
	if (!SessionInterface.IsValid() || !Party || Party->LeaderId != MakeLocalPlayerId() || FriendSteamId.IsEmpty() || MatchState != ENFMatchState::Ended || !SessionInterface->GetNamedSession(PartySessionName))
	{
		return false;
	}
	const uint64 LobbyId = GetSteamLobbyId(SessionInterface, PartySessionName);
	if (LobbyId == 0 || !SteamMatchmaking() || SteamMatchmaking()->GetNumLobbyMembers(CSteamID(LobbyId)) >= NF_MatchRules::MaxPartySize)
	{
		return false;
	}
	IOnlineSubsystem* OnlineSubsystem = Online::GetSubsystem(GetWorld());
	const IOnlineIdentityPtr Identity = OnlineSubsystem ? OnlineSubsystem->GetIdentityInterface() : nullptr;
	const FUniqueNetIdPtr FriendId = Identity.IsValid() ? Identity->CreateUniquePlayerId(FriendSteamId) : nullptr;
	if (!FriendId.IsValid() || Party->Members.Contains(FriendSteamId)) return false;
	return SessionInterface->SendSessionInviteToFriend(0, PartySessionName, *FriendId);
}

bool UNF_MatchmakingSubsystem::LeaveParty(const FString& PlayerId)
{
	const FString LocalPlayerId = MakeLocalPlayerId();
	if (!PlayerId.IsEmpty() && PlayerId != LocalPlayerId)
	{
		return false;
	}
	const FString* PartyId = PlayerToParty.Find(LocalPlayerId);
	if (!PartyId)
	{
		return false;
	}

	FPartyRecord* Party = Parties.Find(*PartyId);
	if (!Party)
	{
		PlayerToParty.Remove(PlayerId);
		return false;
	}

	const FString PartyKey = *PartyId;
	const bool bWasLeader = Party->LeaderId == LocalPlayerId;
	if (MatchState == ENFMatchState::Queueing || MatchState == ENFMatchState::LobbyWaiting)
	{
		CancelMatchmaking(LocalPlayerId);
	}
	for (const FString& Member : Party->Members)
	{
		PlayerToParty.Remove(Member);
	}
	Parties.Remove(PartyKey);
	if (LocalPartyId == PartyKey)
	{
		LocalPartyId.Reset();
	}

	if (SessionInterface.IsValid() && SessionInterface->GetNamedSession(PartySessionName))
	{
		if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(PartyRefreshTimerHandle);
		SessionInterface->DestroySession(PartySessionName);
	}
	return true;
}

bool UNF_MatchmakingSubsystem::StartMatchmaking(const FString& PlayerId)
{
	return StartMatchmakingInQueue(PlayerId, NF_MatchRules::DefaultQueueId);
}

bool UNF_MatchmakingSubsystem::StartMatchmakingInQueue(const FString& PlayerId, FName QueueId)
{
	if (!IsReadyForMatchmakingAfterReturn()) return false;
	const FNFMatchQueueDefinition* QueueDefinition = MatchQueueDefinitions.Find(QueueId);
	if (!QueueDefinition)
	{
		OnMatchmakingFailed.Broadcast(FString::Printf(TEXT("등록되지 않은 매치 대기열입니다: %s"), *QueueId.ToString()));
		return false;
	}
	if (!SessionInterface.IsValid() || PlayerId.IsEmpty() || PlayerId != MakeLocalPlayerId() || (MatchState != ENFMatchState::Ended && MatchState != ENFMatchState::Canceled))
	{
		return false;
	}
	ActiveQueueDefinition = *QueueDefinition;
	if (!LocalPartyId.IsEmpty()) RefreshPartyRoster();

	FNFMatchQueueEntry Entry;
	Entry.QueueId = ActiveQueueDefinition.QueueId;
	if (const FString* PartyId = PlayerToParty.Find(PlayerId))
	{
		FPartyRecord* Party = Parties.Find(*PartyId);
		if (Party && Party->LeaderId != PlayerId)
		{
			OnMatchmakingFailed.Broadcast(TEXT("파티장만 매칭을 시작할 수 있습니다."));
			return false;
		}
		if (Party && Party->Members.Num() > ActiveQueueDefinition.MaxPartySize)
		{
			OnMatchmakingFailed.Broadcast(FString::Printf(TEXT("%s 모드는 최대 %d인 파티까지 참가할 수 있습니다."),
				*ActiveQueueDefinition.DisplayName.ToString(), ActiveQueueDefinition.MaxPartySize));
			return false;
		}
		if (!Party || !SessionInterface->GetNamedSession(PartySessionName))
		{
			return false;
		}
		Entry.PartyId = Party->PartyId;
		Entry.PartyLeaderId = Party->LeaderId;
		Entry.PlayerIds = Party->Members;
	}
	else
	{
		Entry.PartyId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
		Entry.PartyLeaderId = PlayerId;
		Entry.PlayerIds.Add(PlayerId);
	}
	LocalPartyId = Entry.PartyId;
	bTeamsAssigned = false;
	PendingMatchTeams.Reset();
	bMatchLobbyAdmissionClosed = false;
	PendingDedicatedServerAddress.Reset();

	const FDateTime Now = FDateTime::UtcNow();
	MatchQueueStartUtc = LexToString(Now.ToUnixTimestamp());
	if (PlayerToParty.Contains(PlayerId) && !SetSteamLobbyData(GetSteamLobbyId(SessionInterface, PartySessionName), "NF_PARTY_QUEUE_START_UTC", MatchQueueStartUtc))
	{
		OnMatchmakingFailed.Broadcast(TEXT("파티 대기 시작 시각을 Steam Lobby에 기록하지 못했습니다."));
		return false;
	}
	// Only release the previous return guard after the new queue request passes validation.
	bCompletionHandled = false;
	LastMatchResult = FNF_MatchResult();
	CompletionCleanupAttempts = 0;
	NextCompletionCleanupAttempt = 0.0;
	for (const FString& MemberId : Entry.PlayerIds)
	{
		Entry.QueueJoinTimes.Add(Now);
		PlayerPartyId.Add(MemberId, Entry.PartyId);
		PlayerPartyLeaderId.Add(MemberId, Entry.PartyLeaderId);
		PlayerQueueJoinTime.Add(MemberId, Now);
	}
	QueueDeadline = Now + FTimespan::FromSeconds(ActiveQueueDefinition.QueueTimeoutSeconds);
	QueueEntries.Add(MoveTemp(Entry));
	SearchRetryCount = 0;
	SetMatchState(ENFMatchState::Queueing);
	RecalculateQueue();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(QueueTimeoutTimerHandle, this, &ThisClass::HandleQueueTimeout, static_cast<float>(ActiveQueueDefinition.QueueTimeoutSeconds), false);
	}

	FUniqueNetIdPtr LocalUserId;
	if (IOnlineSubsystem* OnlineSubsystem = Online::GetSubsystem(GetWorld()))
	{
		if (IOnlineIdentityPtr Identity = OnlineSubsystem->GetIdentityInterface())
		{
			LocalUserId = Identity->GetUniquePlayerId(0);
		}
	}
	if (!LocalUserId.IsValid())
	{
		CancelMatchmaking(PlayerId);
		OnMatchmakingFailed.Broadcast(TEXT("Steam 로그인 사용자 ID를 가져오지 못했습니다."));
		return false;
	}

	PublishCurrentLobbyMemberData(PartySessionName);
	BeginLobbySearchOrCreate();
	return true;
}

void UNF_MatchmakingSubsystem::CancelMatchmaking(const FString& PlayerId)
{
	ResetLobbyMergeState();
	const FString CancelingPartyId = PlayerPartyId.FindRef(PlayerId).IsEmpty() ? LocalPartyId : PlayerPartyId.FindRef(PlayerId);
	const uint64 MatchLobbyId = GetSteamLobbyId(SessionInterface, MatchSessionName);
	if (MatchLobbyId != 0 && !CancelingPartyId.IsEmpty() && SteamMatchmaking())
	{
		SteamMatchmaking()->SetLobbyMemberData(CSteamID(MatchLobbyId), MemberCanceledPartyKey, TCHAR_TO_UTF8(*CancelingPartyId));
		if (bIsLobbyLeader)
		{
			SetSteamLobbyData(MatchLobbyId, LobbyPartyCanceledKey, CancelingPartyId);
		}
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(QueueTimeoutTimerHandle);
		World->GetTimerManager().ClearTimer(LobbyRefreshTimerHandle);
		World->GetTimerManager().ClearTimer(LobbySearchRetryTimerHandle);
	}
	if (SessionInterface.IsValid() && FindSessionsCompleteHandle.IsValid())
	{
		// Steam 로비 검색은 취소되지 않는다. 결과만 버리고, 끝날 때까지 다음 검색을 미룬다.
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
		AbandonSearch(SessionSearch);
	}
	CancelWholeQueuedParty(PlayerId);
	if (SessionInterface.IsValid() && SessionInterface->GetNamedSession(MatchSessionName))
	{
		DestroySessionCompleteHandle = SessionInterface->AddOnDestroySessionCompleteDelegate_Handle(FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::HandleDestroySessionComplete));
		SessionInterface->DestroySession(MatchSessionName);
	}
	SetMatchState(ENFMatchState::Canceled);
	bIsLobbyLeader = false;
	bTeamsAssigned = false;
	PendingMatchTeams.Reset();
	PendingDedicatedServerAddress.Reset();
	LobbyOwnerId.Reset();
}

bool UNF_MatchmakingSubsystem::StartLocalMatchmaking()
{
	if (ANF_LocalMatchLobbyPlayerController* Controller = GetWorld()
		? Cast<ANF_LocalMatchLobbyPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr)
	{
		QueueDeadline = FDateTime::UtcNow() + FTimespan::FromSeconds(ActiveQueueDefinition.QueueTimeoutSeconds);
		SetMatchState(ENFMatchState::Queueing);
		Controller->ServerSetQueued(true);
		return true;
	}
	FString LocalMatchAddress;
	if (FParse::Value(FCommandLine::Get(), TEXT("NFLocalMatchAddress="), LocalMatchAddress))
	{
		APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
		if (!IsValid(Controller) || LocalMatchAddress.IsEmpty()) return false;
		SetMatchState(ENFMatchState::ServerConnecting);
		Controller->ClientTravel(LocalMatchAddress, TRAVEL_Absolute);
		return true;
	}
	const FString LocalPlayerId = MakeLocalPlayerId();
	// 매칭 UI에서 고른 모드(8인/2v2/1v1)로 시작한다.
	return !LocalPlayerId.IsEmpty() && StartMatchmakingInQueue(LocalPlayerId, SelectedQueueId);
}

bool UNF_MatchmakingSubsystem::SetSelectedMatchQueue(const FName QueueId)
{
	const FNFMatchQueueDefinition* QueueDefinition = MatchQueueDefinitions.Find(QueueId);
	if (!QueueDefinition || (MatchState != ENFMatchState::Ended && MatchState != ENFMatchState::Canceled))
	{
		return false;
	}
	SelectedQueueId = QueueId;
	// 시작 전에도 인원 표시(0 / 4 등)가 고른 모드를 따르도록 현재 큐도 맞춘다. 시작할 때 다시 같은 값으로 정해진다.
	ActiveQueueDefinition = *QueueDefinition;
	OnQueueCountChanged.Broadcast(0, ActiveQueueDefinition.PlayerCount);
	return true;
}

bool UNF_MatchmakingSubsystem::StartLocalMatchmakingInQueue(FName QueueId)
{
	const FString LocalPlayerId = MakeLocalPlayerId();
	return !LocalPlayerId.IsEmpty() && StartMatchmakingInQueue(LocalPlayerId, QueueId);
}

bool UNF_MatchmakingSubsystem::RegisterMatchQueueDefinition(const FNFMatchQueueDefinition& Definition)
{
	if (!NF_IsValidMatchQueueDefinition(Definition))
	{
		UE_LOG(LogProject_NF, Warning, TEXT("Rejected invalid matchmaking queue definition: %s"), *Definition.QueueId.ToString());
		return false;
	}
	MatchQueueDefinitions.Add(Definition.QueueId, Definition);
	return true;
}

TArray<FNFMatchQueueDefinition> UNF_MatchmakingSubsystem::GetAvailableMatchQueues() const
{
	TArray<FNFMatchQueueDefinition> Definitions;
	MatchQueueDefinitions.GenerateValueArray(Definitions);
	Definitions.Sort([](const FNFMatchQueueDefinition& A, const FNFMatchQueueDefinition& B)
	{
		return A.QueueId.ToString() < B.QueueId.ToString();
	});
	return Definitions;
}

void UNF_MatchmakingSubsystem::CancelLocalMatchmaking()
{
	if (ANF_LocalMatchLobbyPlayerController* Controller = GetWorld()
		? Cast<ANF_LocalMatchLobbyPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr)
	{
		Controller->ServerSetQueued(false);
		return;
	}
	CancelMatchmaking(MakeLocalPlayerId());
}

void UNF_MatchmakingSubsystem::UpdateLocalLobbyState(bool bQueued, int32 PlayerCount, const FString& MatchMapPackageName)
{
	if (!MatchMapPackageName.IsEmpty())
	{
		LocalMatchMapPackageName = MatchMapPackageName;
	}
	// 로컬 로비는 별도 큐로 선택만 바꾼다. 현재 선택된 정식 큐의 규칙을 덮어쓰지 않는다.
	ActiveQueueDefinition = MakeLocalTestQueueDefinition();
	RegisterMatchQueueDefinition(ActiveQueueDefinition);
	QueuedPlayerCount = FMath::Clamp(PlayerCount, 0, NF_LocalMatchRules::PlayerCount);
	OnQueueCountChanged.Broadcast(QueuedPlayerCount, NF_LocalMatchRules::PlayerCount);
	if (bQueued)
	{
		if (MatchState != ENFMatchState::Queueing && MatchState != ENFMatchState::LobbyWaiting)
		{
			QueueDeadline = FDateTime::UtcNow() + FTimespan::FromSeconds(ActiveQueueDefinition.QueueTimeoutSeconds);
		}
		SetMatchState(ENFMatchState::LobbyWaiting);
	}
	else if (MatchState != ENFMatchState::Ended && MatchState != ENFMatchState::Canceled)
	{
		SetMatchState(ENFMatchState::Canceled);
	}
}

bool UNF_MatchmakingSubsystem::HandleDedicatedServerReady(const FString& ConnectAddress)
{
	if (MatchState != ENFMatchState::ServerPreparing || !bTeamsAssigned)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("Dedicated server allocation arrived before this match was ready."));
		return false;
	}

	if (!IsServerEndpoint(ConnectAddress))
	{
		UE_LOG(LogProject_NF, Warning, TEXT("Dedicated server allocation returned an empty connect address."));
		return false;
	}

	const uint64 LobbyId = GetSteamLobbyId(SessionInterface, MatchSessionName);
	if (!SteamMatchmaking() || !SteamUser() || LobbyId == 0 ||
		SteamMatchmaking()->GetLobbyOwner(CSteamID(LobbyId)) != SteamUser()->GetSteamID()) return false;
	const FString Published = GetSteamLobbyData(LobbyId, LobbyServerAddressKey);
	if (!Published.IsEmpty()) return Published == ConnectAddress;
	return SetSteamLobbyData(LobbyId, LobbyServerAddressKey, ConnectAddress);
}

bool UNF_MatchmakingSubsystem::TickServerHandoff(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer) return true;
	if (MatchState != ENFMatchState::ServerPreparing && MatchState != ENFMatchState::ServerConnecting)
	{
		ServerHandoffDeadline = 0.0;
		bServerTravelRequested = false;
		// 새 매치 로비는 시도 번호가 0부터 다시 시작하므로 이전 거절 기록을 지운다.
		FailedServerAttempt = INDEX_NONE;
		NextServerAttemptTime = 0.0;
		if (ServerCandidateState != EServerCandidateState::None) ResetServerCandidates();
		return true;
	}
	if (ServerHandoffDeadline == 0.0) ServerHandoffDeadline = FPlatformTime::Seconds() + 360.0;
	if (FPlatformTime::Seconds() >= ServerHandoffDeadline)
	{
		FailServerHandoff(TEXT("서버 접속 또는 팀 준비가 제한시간 안에 완료되지 않았습니다."));
		return true;
	}
	if (bServerTravelRequested)
	{
		// 꺼져 있거나 재시작 중인 서버는 아무 응답도 주지 않는다. InitialConnectTimeout(300초)까지 기다리지 않고,
		// 서버에서 패킷이 한 번도 오지 않은 채 일정 시간이 지나면 이 접속을 실패로 돌려 다음 서버로 넘어간다.
		// 서버가 한 번이라도 응답했다면(맵 로딩 중 등) 건드리지 않는다.
		if (MatchState == ENFMatchState::ServerConnecting && GEngine)
		{
			FWorldContext* Context = GEngine->GetWorldContextFromWorld(World);
			UPendingNetGame* Pending = Context ? Context->PendingNetGame.Get() : nullptr;
			if (Pending && Pending->ConnectionError.IsEmpty())
			{
				const UNetConnection* ServerConnection = Pending->NetDriver ? Pending->NetDriver->ServerConnection.Get() : nullptr;
				const bool bServerResponded = Pending->bSuccessfullyConnected || (ServerConnection && ServerConnection->InTotalPackets > 0);
				if (!bServerResponded && FPlatformTime::Seconds() - ServerConnectStartTime >= ServerNoResponseSeconds)
				{
					UE_LOG(LogProject_NF, Warning, TEXT("[MatchHandoff] No response from %s for %.0f seconds."),
						*PendingDedicatedServerAddress, ServerNoResponseSeconds);
					// 엔진이 다음 Tick에 PendingConnectionFailure로 알리고 접속을 정리한다 → HandleServerConnectFailure.
					Pending->ConnectionError = TEXT("NF_SERVER_NO_RESPONSE");
				}
			}
		}
		const ANF_GameState* State = World->GetGameState<ANF_GameState>();
		if (World->GetNetMode() == NM_Client && State &&
			State->GetMatchPhase() != ENF_MatchPhase::Waiting && State->GetMatchPhase() != ENF_MatchPhase::Finished)
		{
			SetMatchState(ENFMatchState::InProgress);
		}
		return true;
	}
	if (!bTeamsAssigned) return true;
	const uint64 LobbyId = GetSteamLobbyId(SessionInterface, MatchSessionName);
	// 서버 고르기 도중 방장이 나가도 새 방장이 다음 시도를 이어서 게시한다.
	SyncMatchLobbyOwner(LobbyId);
	FString Address = GetSteamLobbyData(LobbyId, LobbyServerAddressKey);
	int32 Attempt = FCString::Atoi(*GetSteamLobbyData(LobbyId, LobbyServerAttemptKey));
	if (bIsLobbyLeader)
	{
		// 첫 시도는 첫 번째 서버, 방장이 거절당하면 다음 서버를 게시한다.
		const bool bFirstAttempt = Address.IsEmpty();
		const bool bAdvance = !bFirstAttempt && FailedServerAttempt == Attempt && FPlatformTime::Seconds() >= NextServerAttemptTime;
		if (bFirstAttempt || bAdvance)
		{
			const int32 NextAttempt = bFirstAttempt ? 0 : Attempt + 1;
			// 서버 명부(또는 Steam 서버 목록) 검색이 끝날 때까지(최대 SteamServerSearchSeconds) 게시를 미룬다.
			if (!PrepareServerCandidates(NextAttempt)) return true;
			if (GetActiveQueueServerAddresses().IsEmpty())
			{
				// 로비에 모은 인원과 다른 모드의 서버로 가지 않도록, 선택한 큐 전용 서버가 없으면 바로 실패시킨다.
				UE_LOG(LogProject_NF, Error, TEXT("[MatchHandoff] No server found or configured for queue %s."),
					*ActiveQueueDefinition.QueueId.ToString());
				FailServerHandoff(TEXT("선택한 매치 모드의 서버를 찾지 못했습니다."));
				return true;
			}
			if (!PublishServerAttempt(LobbyId, NextAttempt))
			{
				FailServerHandoff(TEXT("매치 서버 주소를 로비에 게시하지 못했습니다."));
				return true;
			}
			Address = GetSteamLobbyData(LobbyId, LobbyServerAddressKey);
			Attempt = FCString::Atoi(*GetSteamLobbyData(LobbyId, LobbyServerAttemptKey));
		}
	}
	if (Address.IsEmpty()) return true;
	// 거절당한 시도라면 방장이 다음 서버를 게시할 때까지 기다린다.
	if (FailedServerAttempt == Attempt) return true;
	if (!IsServerEndpoint(Address))
	{
		FailServerHandoff(TEXT("로비에서 전달된 서버 주소가 유효하지 않습니다."));
		return true;
	}
	// The lobby address proves which server was chosen; a client launched with an explicit
	// -NFServerAddress= reaches that same server through its own route (its host, the lobby's port).
	// Steam 릴레이 주소(steam.<SteamID>:<포트>)는 어느 네트워크에서나 같은 경로라 IP로 바꾸지 않는다.
	if (!LocalOverrideServerAddress.IsEmpty() && !Address.StartsWith(TEXT("steam.")))
	{
		const FString LocalAddress = ApplyLocalServerHost(Address, LocalOverrideServerAddress);
		if (!IsServerEndpoint(LocalAddress))
		{
			FailServerHandoff(TEXT("-NFServerAddress 값이 유효하지 않습니다. 형식: IP 또는 IP:포트"));
			return true;
		}
		UE_LOG(LogProject_NF, Display, TEXT("[MatchHandoff] Lobby published %s; using %s for this client."),
			*Address, *LocalAddress);
		Address = LocalAddress;
	}
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	if (!PC || !PC->IsLocalController()) return true;
	PendingDedicatedServerAddress = Address;
	bServerTravelRequested = true;
	ServerConnectStartTime = FPlatformTime::Seconds();
	SetMatchState(ENFMatchState::ServerConnecting);
	// 같은 로비 인원은 같은 토큰을 보내므로 서버가 이 그룹으로 잠기고 다른 그룹은 거절된다.
	// 큐 ID도 함께 보내 서버의 GameMode 모드와 다르면 거절(다음 서버로 이동)되게 한다.
	const FString TravelUrl = FString::Printf(TEXT("%s?%s=%llu?%s=%s"), *Address, ANF_MatchGameSession::MatchTokenOption, LobbyId,
		ANF_MatchGameSession::MatchQueueOption, *ActiveQueueDefinition.QueueId.ToString());
	UE_LOG(LogProject_NF, Display, TEXT("[MatchHandoff] Connecting to %s (attempt %d) with %d teams"),
		*TravelUrl, Attempt, PendingMatchTeams.Num());
	PC->ClientTravel(TravelUrl, TRAVEL_Absolute);
	return true;
}

void UNF_MatchmakingSubsystem::LoadServerAddressesByQueue()
{
	ServerAddressesByQueue.Reset();
	// 서버는 모드별 GameMode로 미리 실행된다. 각 큐는 자기 모드로 뜬 서버 목록만 쓴다.
	for (const TPair<FName, FNFMatchQueueDefinition>& Queue : MatchQueueDefinitions)
	{
		TArray<FString> Addresses;
		ReadServerAddressList(*FString::Printf(TEXT("ServerAddresses_%s"), *Queue.Key.ToString()), Addresses);
		if (Queue.Key == NF_MatchRules::DefaultQueueId && Addresses.IsEmpty())
		{
			// 기존 8인 경로: 서버 여러 개(같은 PC의 7777/7778 등)를 순서대로 시도한다. 목록이 없으면 단일 주소를 쓴다.
			ReadServerAddressList(TEXT("DedicatedServerAddresses"), Addresses);
			if (Addresses.IsEmpty() && IsServerEndpoint(ConfiguredServerAddress))
			{
				Addresses.Add(ConfiguredServerAddress);
			}
		}
		if (!Addresses.IsEmpty())
		{
			UE_LOG(LogProject_NF, Display, TEXT("[MatchHandoff] Queue %s servers: %s"),
				*Queue.Key.ToString(), *FString::Join(Addresses, TEXT(", ")));
			ServerAddressesByQueue.Add(Queue.Key, MoveTemp(Addresses));
		}
	}
}

const TArray<FString>& UNF_MatchmakingSubsystem::GetActiveQueueServerAddresses() const
{
	if (ServerCandidateState == EServerCandidateState::Ready)
	{
		return ServerCandidates;
	}
	static const TArray<FString> Empty;
	const TArray<FString>* Addresses = ServerAddressesByQueue.Find(ActiveQueueDefinition.QueueId);
	return Addresses ? *Addresses : Empty;
}

void UNF_MatchmakingSubsystem::DebugFindSteamServers(const FName QueueId)
{
	const FNFMatchQueueDefinition* Definition = MatchQueueDefinitions.Find(QueueId);
	if (!Definition)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[ServerBrowser] Unknown queue %s."), *QueueId.ToString());
		return;
	}
	TSharedPtr<FNFSteamServerBrowser> Browser = MakeShared<FNFSteamServerBrowser>();
	const FString Tag = ANF_MatchGameSession::MakeSteamServerTag(Definition->QueueId, Definition->RulesVersion, false);
	if (!Browser->Start(Tag))
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[ServerBrowser] Steam server list is not available on this client."));
		return;
	}
	const double StartTime = FPlatformTime::Seconds();
	const double Timeout = SteamServerSearchSeconds;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Browser, StartTime, Timeout, Tag](float)
	{
		if (!Browser->IsComplete() && FPlatformTime::Seconds() - StartTime < Timeout) return true;
		const TArray<FNFSteamServerBrowser::FFoundServer> Found = Browser->GetResults();
		UE_LOG(LogProject_NF, Display, TEXT("[ServerBrowser] %s: %d server(s)%s"), *Tag, Found.Num(),
			Browser->IsComplete() ? TEXT("") : TEXT(" (timed out)"));
		for (const FNFSteamServerBrowser::FFoundServer& Server : Found)
		{
			if (Server.bResponded)
			{
				UE_LOG(LogProject_NF, Display, TEXT("[ServerBrowser]   %s  %d ms (idle confirmed)"), *Server.Address, Server.PingMs);
			}
			else
			{
				UE_LOG(LogProject_NF, Display, TEXT("[ServerBrowser]   %s  (listed only, query port no response)"), *Server.Address);
			}
		}
		Browser->Cancel();
		return false;
	}), 0.5f);
}

namespace
{
	FAutoConsoleCommandWithWorldAndArgs GNFFindSteamServersCommand(
		TEXT("NF.FindSteamServers"),
		TEXT("Search the Steam server list for idle NF dedicated servers. Usage: NF.FindSteamServers [standard_8|duo_4|duel_2]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
			UNF_MatchmakingSubsystem* Matchmaking = GameInstance ? GameInstance->GetSubsystem<UNF_MatchmakingSubsystem>() : nullptr;
			if (Matchmaking)
			{
				Matchmaking->DebugFindSteamServers(Args.Num() > 0 ? FName(*Args[0]) : NF_MatchRules::DefaultQueueId);
			}
		}));
}

void UNF_MatchmakingSubsystem::ResetServerCandidates()
{
	if (SteamServerBrowser.IsValid())
	{
		SteamServerBrowser->Cancel();
	}
	if (ServerDirectoryQuery.IsValid())
	{
		ServerDirectoryQuery->Cancel();
	}
	bSearchingServerDirectory = false;
	ServerCandidateState = EServerCandidateState::None;
	ServerCandidates.Reset();
	ServerCandidateBaseAttempt = 0;
	ServerSearchStartTime = 0.0;
	NextServerSearchTime = 0.0;
}

bool UNF_MatchmakingSubsystem::PrepareServerCandidates(const int32 NextAttempt)
{
	if (ServerCandidateState == EServerCandidateState::Ready) return true;

	const TArray<FString>* Configured = ServerAddressesByQueue.Find(ActiveQueueDefinition.QueueId);
	if (ServerCandidateState == EServerCandidateState::None)
	{
		// 직전 검색에서 빈 서버가 없었으면 잠시 쉬었다가 다시 검색한다.
		if (FPlatformTime::Seconds() < NextServerSearchTime) return false;
		const FString Tag = ANF_MatchGameSession::MakeSteamServerTag(ActiveQueueDefinition.QueueId, ActiveQueueDefinition.RulesVersion, false);
		// 외부 서버 명부가 설정돼 있으면 그것만 쓴다(서버가 직접 idle/busy를 적으므로 Steam 목록보다 정확하다).
		if (!NF_ServerDirectory::GetDirectoryUrl().IsEmpty())
		{
			if (!ServerDirectoryQuery.IsValid()) ServerDirectoryQuery = MakeShared<FNFServerDirectoryQuery>();
			if (ServerDirectoryQuery->Start(ActiveQueueDefinition.QueueId, ActiveQueueDefinition.RulesVersion))
			{
				bSearchingServerDirectory = true;
				ServerCandidateState = EServerCandidateState::Searching;
				ServerSearchStartTime = FPlatformTime::Seconds();
				return false;
			}
			UE_LOG(LogProject_NF, Warning, TEXT("[MatchHandoff] Server directory lookup could not start; falling back to the Steam server list."));
		}
		if (bUseSteamServerBrowser)
		{
			if (!SteamServerBrowser.IsValid()) SteamServerBrowser = MakeShared<FNFSteamServerBrowser>();
			if (SteamServerBrowser->Start(Tag))
			{
				ServerCandidateState = EServerCandidateState::Searching;
				ServerSearchStartTime = FPlatformTime::Seconds();
				return false;
			}
			UE_LOG(LogProject_NF, Warning, TEXT("[MatchHandoff] Steam server list unavailable; using configured addresses."));
		}
	}
	else if (ServerCandidateState == EServerCandidateState::Searching)
	{
		const bool bTimedOut = FPlatformTime::Seconds() - ServerSearchStartTime >= SteamServerSearchSeconds;
		if (bSearchingServerDirectory)
		{
			const bool bDirectoryDone = ServerDirectoryQuery.IsValid() && ServerDirectoryQuery->IsComplete();
			if (!bDirectoryDone && !bTimedOut) return false;
			// 명부를 아예 읽지 못했으면(네트워크·HTTP 오류, 응답 없음) "빈 서버 0개"로 보지 않고
			// 이번 검색만 Steam 서버 목록으로 대신 찾는다. 다음 검색은 다시 명부부터 본다.
			if (!bDirectoryDone || ServerDirectoryQuery->HasFailed())
			{
				if (!bDirectoryDone)
				{
					UE_LOG(LogProject_NF, Warning, TEXT("[MatchHandoff] Server directory lookup timed out after %.0f seconds."), SteamServerSearchSeconds);
				}
				if (ServerDirectoryQuery.IsValid()) ServerDirectoryQuery->Cancel();
				bSearchingServerDirectory = false;
				const FString Tag = ANF_MatchGameSession::MakeSteamServerTag(ActiveQueueDefinition.QueueId, ActiveQueueDefinition.RulesVersion, false);
				if (bUseSteamServerBrowser)
				{
					if (!SteamServerBrowser.IsValid()) SteamServerBrowser = MakeShared<FNFSteamServerBrowser>();
					if (SteamServerBrowser->Start(Tag))
					{
						UE_LOG(LogProject_NF, Warning, TEXT("[MatchHandoff] Server directory unavailable; searching the Steam server list instead."));
						ServerSearchStartTime = FPlatformTime::Seconds();
						return false;
					}
				}
				// Steam 목록도 쓸 수 없으면 잠시 뒤 명부부터 다시 찾는다(전체 제한시간 안에서).
				ServerCandidateState = EServerCandidateState::None;
				NextServerSearchTime = FPlatformTime::Seconds() + SteamServerRetrySeconds;
				UE_LOG(LogProject_NF, Warning, TEXT("[MatchHandoff] Server directory unavailable and no Steam server list; retrying in %.0f seconds."),
					SteamServerRetrySeconds);
				return false;
			}
		}
		else if (!SteamServerBrowser.IsValid() || (!SteamServerBrowser->IsComplete() && !bTimedOut)) return false;
		if (!bSearchingServerDirectory && bTimedOut && !SteamServerBrowser->IsComplete())
		{
			UE_LOG(LogProject_NF, Warning, TEXT("[MatchHandoff] Steam server search timed out after %.0f seconds; using servers found so far."), SteamServerSearchSeconds);
		}
	}

	// 명부(또는 Steam 목록)에서 찾은 빈 서버를 먼저, 설정 주소를 뒤에 붙인다. 설정 주소는 검색이 안 될 때의 안전장치다.
	ServerCandidates.Reset();
	if (bSearchingServerDirectory && ServerCandidateState == EServerCandidateState::Searching)
	{
		if (ServerDirectoryQuery.IsValid())
		{
			for (const FString& Address : ServerDirectoryQuery->GetResults())
			{
				ServerCandidates.AddUnique(Address);
			}
			ServerDirectoryQuery->Cancel();
		}
		bSearchingServerDirectory = false;
	}
	else if (SteamServerBrowser.IsValid() && ServerCandidateState == EServerCandidateState::Searching)
	{
		for (const FNFSteamServerBrowser::FFoundServer& Found : SteamServerBrowser->GetResults())
		{
			ServerCandidates.AddUnique(Found.Address);
		}
		SteamServerBrowser->Cancel();
	}
	const int32 FoundCount = ServerCandidates.Num();
	const bool bSearched = ServerCandidateState == EServerCandidateState::Searching;
	if (bSearched && FoundCount == 0 && (!Configured || Configured->IsEmpty()))
	{
		// 서버 주소는 명부(또는 Steam 목록) 검색으로만 얻는다. 매치가 끝난 서버는 재시작 후 다시 등록되기까지 시간이 걸리고,
		// 다른 그룹이 쓰는 서버는 busy라 검색에서 빠진다. 빈 서버가 보일 때까지 다시 검색한다(전체 제한시간 안에서).
		ServerCandidateState = EServerCandidateState::None;
		NextServerSearchTime = FPlatformTime::Seconds() + SteamServerRetrySeconds;
		UE_LOG(LogProject_NF, Display, TEXT("[MatchHandoff] No idle %s server listed yet; searching again in %.0f seconds."),
			*ActiveQueueDefinition.QueueId.ToString(), SteamServerRetrySeconds);
		return false;
	}
	if (Configured)
	{
		for (const FString& Address : *Configured)
		{
			ServerCandidates.AddUnique(Address);
		}
	}
	ServerCandidateState = EServerCandidateState::Ready;
	ServerCandidateBaseAttempt = NextAttempt;
	UE_LOG(LogProject_NF, Display, TEXT("[MatchHandoff] Queue %s server candidates (%d found): %s"),
		*ActiveQueueDefinition.QueueId.ToString(), FoundCount, *FString::Join(ServerCandidates, TEXT(", ")));
	return true;
}

bool UNF_MatchmakingSubsystem::PublishServerAttempt(const uint64 LobbyId, const int32 Attempt)
{
	const TArray<FString>& ServerAddresses = GetActiveQueueServerAddresses();
	if (ServerAddresses.IsEmpty() || LobbyId == 0 || !SteamMatchmaking() || !SteamUser()
		|| SteamMatchmaking()->GetLobbyOwner(CSteamID(LobbyId)) != SteamUser()->GetSteamID())
	{
		return false;
	}
	const int32 Index = FMath::Max(0, Attempt - ServerCandidateBaseAttempt) % ServerAddresses.Num();
	const FString& Address = ServerAddresses[Index];
	// 주소를 먼저 바꾸고 시도 번호를 나중에 바꾼다. 반대로 하면 클라이언트가 새 번호와 옛 주소를 함께 읽어
	// 이미 거절된 서버로 다시 접속한다.
	if (!SetSteamLobbyData(LobbyId, LobbyServerAddressKey, Address)
		|| !SetSteamLobbyData(LobbyId, LobbyServerAttemptKey, FString::FromInt(Attempt)))
	{
		return false;
	}
	UE_LOG(LogProject_NF, Display, TEXT("[MatchHandoff] Published server attempt %d: %s"), Attempt, *Address);
	return true;
}

void UNF_MatchmakingSubsystem::HandleServerConnectFailure(UWorld* FailedWorld, const FString& Error, const bool bPendingConnection)
{
	// 접속 승인 단계(PendingNetGame)의 실패는 엔진이 월드 없이(nullptr) 알린다(UEngine::TickWorldTravel).
	// 서버의 "사용 중" 거절도 이 경로로 오므로 nullptr도 받아야 한다.
	if ((FailedWorld && FailedWorld != GetWorld()) || MatchState != ENFMatchState::ServerConnecting) return;

	// 서버 월드에 들어가기 전에 "사용 중"으로 거절되었거나 응답이 없으면(재시작 중 등) 다음 서버로 넘어간다.
	// 이미 서버 월드에 들어간 뒤의 끊김은 기존처럼 매치 실패로 처리한다.
	const bool bNotJoinedYet = !IsValid(FailedWorld) || FailedWorld->GetNetMode() != NM_Client;
	const bool bServerBusy = Error.Contains(ANF_MatchGameSession::BusyErrorCode);
	const uint64 LobbyId = GetSteamLobbyId(SessionInterface, MatchSessionName);
	if (!bNotJoinedYet || (!bServerBusy && !bPendingConnection) || LobbyId == 0)
	{
		FailServerHandoff(Error);
		return;
	}

	// 엔진은 접속 실패 직후 기본 맵(L_Title)으로 돌려보내는 "?closed" 이동을 예약한다.
	// 다음 서버로 바로 다시 접속하려고 그 이동만 취소한다. 코어 티커는 같은 프레임의 엔진 Tick 뒤에 돌고,
	// 예약된 이동은 다음 프레임에 처리되므로 여기서 지우면 로비 화면에 그대로 남는다.
	TWeakObjectPtr<UWorld> WeakFailedWorld = IsValid(FailedWorld) ? FailedWorld : GetWorld();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [WeakFailedWorld](float)
	{
		if (UWorld* World = WeakFailedWorld.Get(); World && GEngine)
		{
			if (FWorldContext* Context = GEngine->GetWorldContextFromWorld(World); Context && Context->TravelURL.Contains(TEXT("closed")))
			{
				Context->TravelURL.Empty();
			}
		}
		return false;
	}), 0.0f);

	FailedServerAttempt = FCString::Atoi(*GetSteamLobbyData(LobbyId, LobbyServerAttemptKey));
	// 한 바퀴를 다 돌았으면(모든 서버가 사용 중) 잠시 쉬었다가 처음 서버부터 다시 시도한다.
	const int32 ServerCount = GetActiveQueueServerAddresses().Num();
	const bool bWrapsAround = ServerCount > 0 && (FMath::Max(0, FailedServerAttempt - ServerCandidateBaseAttempt) + 1) % ServerCount == 0;
	NextServerAttemptTime = FPlatformTime::Seconds() + (bWrapsAround ? AllServersBusyRetrySeconds : 0.0);
	if (bWrapsAround && bIsLobbyLeader)
	{
		// 후보를 한 바퀴 다 돌았으면 다음 바퀴 전에 서버 명부(또는 Steam 목록)를 새로 검색한다(새로 뜬 서버·풀린 서버 반영).
		ResetServerCandidates();
	}
	bServerTravelRequested = false;
	PendingDedicatedServerAddress.Reset();
	// 대기 상태로 돌아가도 전체 제한시간은 처음 정한 값을 유지한다.
	const double HandoffDeadline = ServerHandoffDeadline;
	SetMatchState(ENFMatchState::ServerPreparing);
	ServerHandoffDeadline = HandoffDeadline;
	UE_LOG(LogProject_NF, Warning, TEXT("[MatchHandoff] Server attempt %d unavailable (%s). Waiting for the next server."),
		FailedServerAttempt, *Error);
}

void UNF_MatchmakingSubsystem::HandleVersionMismatch(const FString& Error)
{
	if (bVersionMismatch || IsRunningDedicatedServer()) return;
	bVersionMismatch = true;
	UE_LOG(LogProject_NF, Error, TEXT("[Version] Connection rejected: game version mismatch (local ProjectVersion=%s). %s"),
		*FNetworkVersion::GetProjectVersion(), *Error);

	// Steam 로비를 나가고 매칭 상태를 정리한다. 로비로 돌아가는 이동(RequestReturnToMatchmaking)은 하지 않는다.
	// 엔진이 접속 실패 처리로 기본 맵(L_Title)으로 보내고, 타이틀이 HasVersionMismatch()를 보고 종료한다.
	if (MatchState != ENFMatchState::Ended && MatchState != ENFMatchState::Canceled)
	{
		CancelMatchmaking(MakeLocalPlayerId());
	}
	bServerTravelRequested = false;
	PendingDedicatedServerAddress.Reset();
}

void UNF_MatchmakingSubsystem::FailServerHandoff(const FString& Reason)
{
	FNF_MatchResult Result;
	Result.Outcome = ENF_MatchOutcome::Aborted;
	Result.EndReason = ENF_MatchEndReason::RuntimeFailure;
	Result.WinningTeamId = INDEX_NONE;
	Result.Message = Reason;
	UE_LOG(LogProject_NF, Error, TEXT("[MatchHandoff] %s"), *Reason);
	OnMatchmakingFailed.Broadcast(Reason);
	if (!RequestReturnToMatchmaking(Result)) CancelLocalMatchmaking();
}

bool UNF_MatchmakingSubsystem::GetPendingMatchTeams(TArray<FNFMatchTeamAssignment>& OutTeams) const
{
	OutTeams = PendingMatchTeams;
	return bTeamsAssigned && !PendingMatchTeams.IsEmpty();
}

FString UNF_MatchmakingSubsystem::GetLocalMatchPlayerId() const
{
	return MakeLocalPlayerId();
}

void UNF_MatchmakingSubsystem::HandleDedicatedMatchAborted(const FString& Reason)
{
	if (bCompletionHandled) return;
	PendingMatchTeams.Reset();
	PendingDedicatedServerAddress.Reset();
	bTeamsAssigned = false;
	CancelMatchmaking(MakeLocalPlayerId());
	OnMatchmakingFailed.Broadcast(Reason);
}

void UNF_MatchmakingSubsystem::HandleDedicatedMatchCompleted(const FNF_MatchResult& Result)
{
	if (!RequestReturnToMatchmaking(Result))
	{
		UE_LOG(LogProject_NF, Error, TEXT("Match result return request was rejected."));
	}
}

bool UNF_MatchmakingSubsystem::RequestReturnToMatchmaking(const FNF_MatchResult& Result)
{
	const bool bVictory = Result.Outcome == ENF_MatchOutcome::Victory &&
		Result.EndReason == ENF_MatchEndReason::EscapeSucceeded && Result.WinningTeamId > 0;
	const bool bAborted = Result.Outcome == ENF_MatchOutcome::Aborted &&
		Result.EndReason != ENF_MatchEndReason::None &&
		Result.EndReason != ENF_MatchEndReason::EscapeSucceeded && Result.WinningTeamId == INDEX_NONE;
	UWorld* World = GetWorld();
	if ((!bVictory && !bAborted) || !IsValid(World) || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	// The server RPC may precede GameState replication. Do not require Finished here.
	if (bCompletionHandled) return true;

	// 경기가 끝나면 타이틀이 아니라 로비로 돌려보낸다. [NF.Matchmaking] MatchReturnMap으로 바꿀 수 있고,
	// 그 맵이 없으면 GameDefaultMap(타이틀)으로 돌아간다.
	FString MenuMap = TEXT("/Game/ProjectNF/Dev/Level/L_Lobby.L_Lobby");
	GConfig->GetString(TEXT("NF.Matchmaking"), TEXT("MatchReturnMap"), MenuMap, GGameIni);
	FString MenuPackage = FSoftObjectPath(MenuMap).GetLongPackageName();
	const bool bReturnMapExists = !MenuPackage.IsEmpty() && FPackageName::DoesPackageExist(MenuPackage);
	if (!bReturnMapExists)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("Match return map is missing (%s). Falling back to GameDefaultMap."), *MenuMap);
		GConfig->GetString(TEXT("/Script/EngineSettings.GameMapsSettings"), TEXT("GameDefaultMap"), MenuMap, GEngineIni);
		MenuPackage = FSoftObjectPath(MenuMap).GetLongPackageName();
	}
	if (MenuPackage.IsEmpty() || !FPackageName::DoesPackageExist(MenuPackage))
	{
		UE_LOG(LogProject_NF, Error, TEXT("Match return requires an existing GameDefaultMap: %s"), *MenuMap);
		return false;
	}

	// Set the guard before broadcasts: UI callbacks may request the same return again.
	bCompletionHandled = true;
	bCompletionCleanupPending = true;
	bCompletionCleanupFailed = false;
	LastMatchResult = Result;
	ResetStateForMatchReturn();
	SetMatchState(ENFMatchState::Ended);
	OnQueueCountChanged.Broadcast(0, ActiveQueueDefinition.PlayerCount);
	OnMatchCompleted.Broadcast(LastMatchResult);

	// Only local OSS membership is cleaned here; the dedicated server owns its shutdown.
	RetryCompletedMatchCleanup();
	// 타이틀로 대신 돌아가는 경우에는 표시하지 않는다(타이틀 → 로비 진입은 인트로를 그대로 보여 준다).
	bReturnedFromMatch = bReturnMapExists;
	UGameplayStatics::OpenLevel(this, FName(*MenuPackage), true);
	return true;
}

bool UNF_MatchmakingSubsystem::ConsumeReturnedFromMatch()
{
	const bool bReturned = bReturnedFromMatch;
	bReturnedFromMatch = false;
	return bReturned;
}

bool UNF_MatchmakingSubsystem::IsReadyForMatchmakingAfterReturn() const
{
	return SessionInterface.IsValid() && !bCompletionCleanupPending && !bCompletionCleanupFailed;
}

void UNF_MatchmakingSubsystem::ResetStateForMatchReturn()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(QueueTimeoutTimerHandle);
		World->GetTimerManager().ClearTimer(LobbyRefreshTimerHandle);
		World->GetTimerManager().ClearTimer(PartyRefreshTimerHandle);
		World->GetTimerManager().ClearTimer(LobbySearchRetryTimerHandle);
	}
	PendingMatchTeams.Reset();
	PendingDedicatedServerAddress.Reset();
	QueueEntries.Reset();
	Parties.Reset();
	PlayerToParty.Reset();
	PlayerPartyId.Reset();
	PlayerPartyLeaderId.Reset();
	PlayerQueueJoinTime.Reset();
	MatchMemberPartyIds.Reset();
	PreviousMatchMembers.Reset();
	LocalPartyId.Reset();
	PendingPartyId.Reset();
	PendingPartyLeaderId.Reset();
	LobbyOwnerId.Reset();
	MatchQueueStartUtc.Reset();
	QueueDeadline = FDateTime();
	SessionSearch.Reset();
	bTeamsAssigned = false;
	bIsLobbyLeader = false;
	bMatchLobbyAdmissionClosed = false;
	bJoiningPartyMatchInvite = false;
	bCreateSessionInFlight = false;
	QueuedPlayerCount = 0;
	// Detach outstanding one-shot lobby operations before the next matchmaking attempt.
	// Keep participant/invite subscriptions, which are owned for the subsystem lifetime.
	if (SessionInterface.IsValid())
	{
		if (FindSessionsCompleteHandle.IsValid())
		{
			SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
			SessionInterface->CancelFindSessions();
		}
		if (CreateSessionCompleteHandle.IsValid())
			SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
		if (JoinSessionCompleteHandle.IsValid())
			SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
		if (DestroySessionCompleteHandle.IsValid())
			SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
	}
	FindSessionsCompleteHandle.Reset();
	CreateSessionCompleteHandle.Reset();
	JoinSessionCompleteHandle.Reset();
	DestroySessionCompleteHandle.Reset();
	SearchRetryCount = 0;
	ResetLobbyMergeState();
}

void UNF_MatchmakingSubsystem::RetryCompletedMatchCleanup()
{
	if (!bCompletionHandled || CompletionCleanupTicker.IsValid()) return;
	bCompletionCleanupPending = true;
	bCompletionCleanupFailed = false;
	CompletionCleanupAttempts = 0;
	NextCompletionCleanupAttempt = 0.0;
	CompletionCleanupTicker = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &ThisClass::TickCompletedMatchCleanup), 1.0f);
}

bool UNF_MatchmakingSubsystem::TickCompletedMatchCleanup(float DeltaTime)
{
	if (!SessionInterface.IsValid())
	{
		bCompletionCleanupPending = false;
		bCompletionCleanupFailed = true;
		CompletionCleanupTicker.Reset();
		UE_LOG(LogProject_NF, Error, TEXT("Match return cleanup cannot verify sessions: online session interface is unavailable."));
		OnMatchCleanupFinished.Broadcast(false);
		return false;
	}
	const bool bHasMatch = SessionInterface->GetNamedSession(MatchSessionName) != nullptr;
	const bool bHasParty = SessionInterface->GetNamedSession(PartySessionName) != nullptr;
	if (!bHasMatch && !bHasParty)
	{
		bCompletionCleanupPending = false;
		bCompletionCleanupFailed = false;
		CompletionCleanupTicker.Reset();
		OnMatchCleanupFinished.Broadcast(true);
		return false;
	}
	const double Now = FPlatformTime::Seconds();
	if (Now < NextCompletionCleanupAttempt) return true;
	if (CompletionCleanupAttempts >= 3)
	{
		bCompletionCleanupPending = false;
		bCompletionCleanupFailed = true;
		CompletionCleanupTicker.Reset();
		UE_LOG(LogProject_NF, Warning, TEXT("Match return session cleanup failed/timed out. RetryCompletedMatchCleanup is required before requeueing."));
		OnMatchCleanupFinished.Broadcast(false);
		return false;
	}
	++CompletionCleanupAttempts;
	NextCompletionCleanupAttempt = Now + 10.0;
	// Observe actual named-session removal, including when completion callbacks are lost.
	// Never overlap a destroy already in progress; a stuck operation times out above.
	for (FName Name : { MatchSessionName, PartySessionName })
	{
		const EOnlineSessionState::Type State = SessionInterface->GetSessionState(Name);
		if (SessionInterface->GetNamedSession(Name) && State != EOnlineSessionState::Destroying && State != EOnlineSessionState::Creating)
		{
			if (!SessionInterface->DestroySession(Name))
			{
				UE_LOG(LogProject_NF, Warning, TEXT("Match return cleanup request rejected: %s"), *Name.ToString());
			}
		}
	}
	return true;
}

void UNF_MatchmakingSubsystem::PublishMatchTeamsAssigned(const TArray<FNFMatchTeamAssignment>& Teams)
{
	PendingMatchTeams = Teams;
	bTeamsAssigned = !PendingMatchTeams.IsEmpty();
	OnMatchTeamsAssigned.Broadcast(PendingMatchTeams);
}

int32 UNF_MatchmakingSubsystem::GetQueueElapsedSeconds() const
{
	if (MatchState != ENFMatchState::Queueing && MatchState != ENFMatchState::LobbyWaiting && MatchState != ENFMatchState::ServerPreparing)
	{
		return 0;
	}
	const FDateTime QueueStart = QueueDeadline - FTimespan::FromSeconds(ActiveQueueDefinition.QueueTimeoutSeconds);
	return FMath::Max(0, static_cast<int32>((FDateTime::UtcNow() - QueueStart).GetTotalSeconds()));
}

void UNF_MatchmakingSubsystem::SetMatchState(ENFMatchState NewState)
{
	if (MatchState != NewState)
	{
		if (NewState == ENFMatchState::ServerPreparing)
		{
			ServerHandoffDeadline = FPlatformTime::Seconds() + 360.0;
			bServerTravelRequested = false;
		}
		MatchState = NewState;
		OnMatchStateChanged.Broadcast(MatchState);
	}
}

void UNF_MatchmakingSubsystem::RecalculateQueue()
{
	QueuedPlayerCount = 0;
	for (const FNFMatchQueueEntry& Entry : QueueEntries)
	{
		QueuedPlayerCount += Entry.PlayerIds.Num();
	}
	OnQueueCountChanged.Broadcast(QueuedPlayerCount, ActiveQueueDefinition.PlayerCount);

	if (QueuedPlayerCount >= ActiveQueueDefinition.PlayerCount)
	{
		// Lobby member metadata must be validated by the owner before any client enters preparation.
		return;
	}

	if (MatchState == ENFMatchState::Queueing)
	{
		SetMatchState(ENFMatchState::LobbyWaiting);
	}
}

void UNF_MatchmakingSubsystem::HandleQueueTimeout()
{
	if (bCompletionHandled) return;
	if (MatchState == ENFMatchState::Queueing || MatchState == ENFMatchState::LobbyWaiting)
	{
		OnMatchmakingFailed.Broadcast(FString::Printf(TEXT("대기열 참가 후 %d분 내에 %d명이 모이지 않아 매칭이 취소되었습니다."),
			ActiveQueueDefinition.QueueTimeoutSeconds / 60, ActiveQueueDefinition.PlayerCount));
		CancelMatchmaking(MakeLocalPlayerId());
	}
}

void UNF_MatchmakingSubsystem::HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (bCompletionHandled) return;
	if (SessionName != MatchSessionName && SessionName != PartySessionName)
	{
		return;
	}
	SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
	bCreateSessionInFlight = false;
	if (SessionName == MatchSessionName && MatchState == ENFMatchState::Canceled)
	{
		SessionInterface->DestroySession(MatchSessionName);
		return;
	}
	if (!bWasSuccessful)
	{
		if (SessionName == PartySessionName)
		{
			PlayerToParty.Remove(MakeLocalPlayerId());
			PlayerPartyId.Remove(MakeLocalPlayerId());
			PlayerPartyLeaderId.Remove(MakeLocalPlayerId());
			Parties.Remove(LocalPartyId);
			LocalPartyId.Reset();
			OnMatchmakingFailed.Broadcast(TEXT("Steam 파티 Lobby 생성에 실패했습니다."));
		}
		else
		{
			CancelMatchmaking(MakeLocalPlayerId());
			OnMatchmakingFailed.Broadcast(TEXT("Steam 매치 Lobby 생성에 실패했습니다."));
		}
		return;
	}
	if (SessionName == PartySessionName)
	{
		PublishCurrentLobbyMemberData(PartySessionName);
		if (UWorld* World = GetWorld()) World->GetTimerManager().SetTimer(PartyRefreshTimerHandle, this, &ThisClass::RefreshPartyRoster, 1.0f, true);
		return;
	}
	bIsLobbyLeader = true;
	LobbyOwnerId = MakeLocalPlayerId();
	NextLobbyMergeSearchTime = FPlatformTime::Seconds() + FMath::FRandRange(LobbyMergeSearchMinSeconds, LobbyMergeSearchMaxSeconds);
	SetSteamLobbyData(GetSteamLobbyId(SessionInterface, MatchSessionName), LobbyMatchStateKey, TEXT("LobbyWaiting"));
	PublishCurrentLobbyMemberData(MatchSessionName, MatchQueueStartUtc);
	InvitePartyMembersToMatchLobby();
	RefreshLobbyPlayerCount();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(LobbyRefreshTimerHandle, this, &ThisClass::RefreshLobbyPlayerCount, 1.0f, true);
	}
	SetMatchState(ENFMatchState::LobbyWaiting);
}

void UNF_MatchmakingSubsystem::HandleJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
	if (bCompletionHandled) return;
	if ((SessionName == MatchSessionName || SessionName == PartySessionName) && SessionInterface.IsValid())
	{
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
	}
	if (SessionName == MatchSessionName && MatchState == ENFMatchState::Canceled)
	{
		if (SessionInterface->GetNamedSession(MatchSessionName)) SessionInterface->DestroySession(MatchSessionName);
		return;
	}
	if ((SessionName == MatchSessionName || SessionName == PartySessionName) && Result != EOnJoinSessionCompleteResult::Success)
	{
		if (SessionName == PartySessionName)
		{
			PendingPartyId.Reset();
			OnMatchmakingFailed.Broadcast(TEXT("Steam 파티 Lobby 참가에 실패했습니다."));
		}
		else
		{
			if (bMovingToMergeLobby)
			{
				// 옮겨 가려던 로비가 그사이 찼거나 사라졌다. 아래 재검색이 다른 로비에 넣거나 새로 만든다.
				UE_LOG(LogProject_NF, Display, TEXT("[Matchmaking] Lobby merge join failed. Searching again."));
				bMovingToMergeLobby = false;
				PendingMergeTarget.Reset();
			}
			if (bJoiningPartyMatchInvite)
			{
				bJoiningPartyMatchInvite = false;
				OnMatchmakingFailed.Broadcast(TEXT("파티원이 매치 Lobby에 참가하지 못해 파티 대기열을 취소했습니다."));
				CancelMatchmaking(MakeLocalPlayerId());
			}
			else
			{
				OnMatchmakingFailed.Broadcast(TEXT("Steam Match Lobby 참가에 실패했습니다. 다시 검색합니다."));
				++SearchRetryCount;
				BeginLobbySearchOrCreate();
			}
		}
	}
	else if (SessionName == PartySessionName && Result == EOnJoinSessionCompleteResult::Success)
	{
		const uint64 PartyLobbyId = GetSteamLobbyId(SessionInterface, PartySessionName);
		LocalPartyId = PendingPartyId.IsEmpty() ? GetSteamLobbyData(PartyLobbyId, "NF_PARTY_ID") : PendingPartyId;
		PendingPartyId.Reset();
		PendingPartyLeaderId = GetSteamLobbyData(PartyLobbyId, "NF_PARTY_LEADER");
		if (PartyLobbyId == 0 || LocalPartyId.IsEmpty() || PendingPartyLeaderId.IsEmpty() || !SteamMatchmaking() || SteamMatchmaking()->GetNumLobbyMembers(CSteamID(PartyLobbyId)) > NF_MatchRules::MaxPartySize)
		{
			OnMatchmakingFailed.Broadcast(TEXT("파티 Lobby 메타데이터 또는 최대 인원이 유효하지 않습니다."));
			SessionInterface->DestroySession(PartySessionName);
			LocalPartyId.Reset();
			return;
		}
		FPartyRecord Party;
		Party.PartyId = LocalPartyId;
		Party.LeaderId = PendingPartyLeaderId;
		Party.Members.Add(MakeLocalPlayerId());
		Parties.Add(LocalPartyId, MoveTemp(Party));
		PlayerToParty.Add(MakeLocalPlayerId(), LocalPartyId);
		PlayerPartyId.Add(MakeLocalPlayerId(), LocalPartyId);
		PlayerPartyLeaderId.Add(MakeLocalPlayerId(), PendingPartyLeaderId);
		PublishCurrentLobbyMemberData(PartySessionName);
		RefreshPartyRoster();
		if (UWorld* World = GetWorld()) World->GetTimerManager().SetTimer(PartyRefreshTimerHandle, this, &ThisClass::RefreshPartyRoster, 1.0f, true);
	}
	else if (SessionName == MatchSessionName && Result == EOnJoinSessionCompleteResult::Success)
	{
		const bool bJoinedThroughPartyInvite = bJoiningPartyMatchInvite;
		bJoiningPartyMatchInvite = false;
		bIsLobbyLeader = false;
		if (bMovingToMergeLobby)
		{
			UE_LOG(LogProject_NF, Display, TEXT("[Matchmaking] Moved into a larger match lobby."));
		}
		bMovingToMergeLobby = false;
		PendingMergeTarget.Reset();
		NextLobbyMergeSearchTime = FPlatformTime::Seconds() + FMath::FRandRange(LobbyMergeSearchMinSeconds, LobbyMergeSearchMaxSeconds);
		const uint64 JoinedMatchLobbyId = GetSteamLobbyId(SessionInterface, MatchSessionName);
		LobbyOwnerId = SteamMatchmaking() && JoinedMatchLobbyId != 0 ? LexToString(SteamMatchmaking()->GetLobbyOwner(CSteamID(JoinedMatchLobbyId)).ConvertToUint64()) : FString();
		const FString LocalId = MakeLocalPlayerId();
		const FString LocalQueueStart = GetSteamLobbyMemberData(JoinedMatchLobbyId, FCString::Strtoui64(*LocalId, nullptr, 10), MemberQueueStartKey);
		if (!LocalQueueStart.IsEmpty())
		{
			MatchQueueStartUtc = LocalQueueStart;
			QueueDeadline = FDateTime::FromUnixTimestamp(FCString::Atoi64(*LocalQueueStart)) + FTimespan::FromSeconds(ActiveQueueDefinition.QueueTimeoutSeconds);
		}
		SetMatchState(ENFMatchState::LobbyWaiting);
		PublishCurrentLobbyMemberData(MatchSessionName, MatchQueueStartUtc);
		if (!bJoinedThroughPartyInvite) InvitePartyMembersToMatchLobby();
		RefreshLobbyPlayerCount();
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(LobbyRefreshTimerHandle, this, &ThisClass::RefreshLobbyPlayerCount, 1.0f, true);
		}
	}
}

void UNF_MatchmakingSubsystem::HandleDestroySessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (SessionName == MatchSessionName && SessionInterface.IsValid())
	{
		SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
	}
	if (SessionName != MatchSessionName || !bMovingToMergeLobby)
	{
		return;
	}
	// 로비 합치기: 지금 로비를 나왔으니 더 큰 로비에 참가한다.
	if (!SessionInterface.IsValid() || !PendingMergeTarget.IsValid() || MatchState != ENFMatchState::LobbyWaiting || bCompletionHandled)
	{
		bMovingToMergeLobby = false;
		PendingMergeTarget.Reset();
		return;
	}
	const FOnlineSessionSearchResult Target = *PendingMergeTarget;
	JoinSessionCompleteHandle = SessionInterface->AddOnJoinSessionCompleteDelegate_Handle(
		FOnJoinSessionCompleteDelegate::CreateUObject(this, &ThisClass::HandleJoinSessionComplete));
	if (SessionInterface->JoinSession(0, MatchSessionName, Target))
	{
		LobbyOwnerId = Target.Session.OwningUserId.IsValid() ? Target.Session.OwningUserId->ToString() : FString();
		return;
	}
	SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
	UE_LOG(LogProject_NF, Warning, TEXT("[Matchmaking] Could not start joining the merge lobby. Searching again."));
	bMovingToMergeLobby = false;
	PendingMergeTarget.Reset();
	SearchRetryCount = 0;
	BeginLobbySearchOrCreate();
}

void UNF_MatchmakingSubsystem::HandleLobbyMemberJoined(FName SessionName, const FUniqueNetId& MemberId)
{
	if (bCompletionHandled) return;
	if (SessionName == PartySessionName)
	{
		RefreshPartyRoster();
		return;
	}
	if (SessionName != MatchSessionName || (MatchState != ENFMatchState::Queueing && MatchState != ENFMatchState::LobbyWaiting))
	{
		return;
	}
	RefreshLobbyPlayerCount();
}

void UNF_MatchmakingSubsystem::HandleLobbyMemberLeft(FName SessionName, const FUniqueNetId& MemberId, EOnSessionParticipantLeftReason Reason)
{
	if (bCompletionHandled) return;
	if (SessionName == PartySessionName)
	{
		if (MatchState == ENFMatchState::Queueing || MatchState == ENFMatchState::LobbyWaiting)
		{
			const uint64 MatchLobbyId = GetSteamLobbyId(SessionInterface, MatchSessionName);
			if (MatchLobbyId != 0 && SteamMatchmaking())
			{
				SteamMatchmaking()->SetLobbyMemberData(CSteamID(MatchLobbyId), MemberCanceledPartyKey, TCHAR_TO_UTF8(*LocalPartyId));
				if (bIsLobbyLeader) SetSteamLobbyData(MatchLobbyId, LobbyPartyCanceledKey, LocalPartyId);
			}
			CancelMatchmaking(MakeLocalPlayerId());
		}
		else
		{
			RefreshPartyRoster();
		}
		return;
	}
	if (SessionName != MatchSessionName || (MatchState != ENFMatchState::Queueing && MatchState != ENFMatchState::LobbyWaiting))
	{
		return;
	}
	// 로비 합치기로 스스로 나가는 중이면 취소로 보지 않는다.
	if (bMovingToMergeLobby)
	{
		return;
	}
	const FString LeavingPlayerId = MemberId.ToString();
	// 소유자가 나가도 매칭을 취소하지 않는다. Steam이 남은 멤버에게 소유권을 넘기므로 새 소유자를 반영한다.
	// 아직 소유권이 넘어오지 않았으면 1초 주기의 RefreshLobbyPlayerCount에서 다시 반영된다.
	SyncMatchLobbyOwner(GetSteamLobbyId(SessionInterface, MatchSessionName));
	if (const FString* DepartingPartyId = MatchMemberPartyIds.Find(LeavingPlayerId))
	{
		const uint64 CurrentLobbyId = GetSteamLobbyId(SessionInterface, MatchSessionName);
		if (bIsLobbyLeader)
		{
			SetSteamLobbyData(CurrentLobbyId, LobbyPartyCanceledKey, *DepartingPartyId);
		}
	}
	CancelWholeQueuedParty(LeavingPlayerId);
	if (LeavingPlayerId == MakeLocalPlayerId())
	{
		CancelMatchmaking(LeavingPlayerId);
		return;
	}
	RefreshLobbyPlayerCount();
}

void UNF_MatchmakingSubsystem::BeginLobbySearchOrCreate()
{
	if (!SessionInterface.IsValid())
	{
		CancelMatchmaking(MakeLocalPlayerId());
		return;
	}
	// 재시도 타이머가 취소 뒤에 남아 있었을 수 있다.
	if (MatchState != ENFMatchState::Queueing && MatchState != ENFMatchState::LobbyWaiting)
	{
		return;
	}
	// 이전 검색(취소된 매칭·로비 합치기 검색 포함)이 Steam에서 끝나기 전에 검색하면 무시되고 엉뚱한 완료 알림만 받는다.
	// 재시도 횟수는 쓰지 않고 잠시 뒤 다시 확인한다.
	if (FindSessionsCompleteHandle.IsValid())
	{
		return;
	}
	if (IsLobbySearchInFlight())
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(LobbySearchRetryTimerHandle, this, &ThisClass::BeginLobbySearchOrCreate, LobbySearchBusyRetrySeconds, false);
		}
		return;
	}

	SessionSearch = MakeShared<FOnlineSessionSearch>();
	SessionSearch->bIsLanQuery = false;
	SessionSearch->MaxSearchResults = 100;
	// Without SEARCH_LOBBIES the Steam OSS queries dedicated game servers, never finds other players'
	// match lobbies, and every client ends up creating its own lobby.
	SessionSearch->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
	SessionSearch->QuerySettings.Set(MatchmakingSessionKey, true, EOnlineComparisonOp::Equals);
	SessionSearch->QuerySettings.Set(MatchQueueIdKey, ActiveQueueDefinition.QueueId.ToString(), EOnlineComparisonOp::Equals);
	SessionSearch->QuerySettings.Set(MatchRulesVersionKey, LexToString(ActiveQueueDefinition.RulesVersion), EOnlineComparisonOp::Equals);
	FindSessionsCompleteHandle = SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &ThisClass::HandleFindSessionsComplete));
	const bool bSearchStarted = SessionInterface->FindSessions(0, SessionSearch.ToSharedRef());
	if (bSearchStarted && !IsSearchRunning(SessionSearch))
	{
		// Steam이 "이전 검색 진행 중"으로 이 검색을 무시했다(true만 돌려준다). 진행 중인 검색이 끝난 뒤 다시 시도한다.
		UE_LOG(LogProject_NF, Display, TEXT("[Matchmaking] Steam ignored the lobby search because another search is pending. Retrying."));
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
		SessionSearch.Reset();
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(LobbySearchRetryTimerHandle, this, &ThisClass::BeginLobbySearchOrCreate, LobbySearchBusyRetrySeconds, false);
		}
		return;
	}
	if (!bSearchStarted)
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
		SessionSearch.Reset();
		if (SearchRetryCount < MaxLobbySearchRetries)
		{
			++SearchRetryCount;
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().SetTimer(LobbySearchRetryTimerHandle, this, &ThisClass::BeginLobbySearchOrCreate, FMath::FRandRange(LobbySearchRetryMinSeconds, LobbySearchRetryMaxSeconds), false);
				return;
			}
		}
		OnMatchmakingFailed.Broadcast(TEXT("Steam Lobby 검색을 시작하지 못했습니다."));
		CancelMatchmaking(MakeLocalPlayerId());
	}
}

void UNF_MatchmakingSubsystem::HandleFindSessionsComplete(bool bWasSuccessful)
{
	if (bCompletionHandled) return;
	if (!SessionInterface.IsValid())
	{
		return;
	}
	// Steam OSS는 어느 검색이 끝나든 모든 완료 핸들러를 부른다. 내 검색이 아직 돌고 있으면 다른 검색(버린 검색 등)의 알림이므로 계속 기다린다.
	if (IsSearchRunning(SessionSearch))
	{
		return;
	}
	SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
	if (!PendingPartyId.IsEmpty())
	{
		if (bWasSuccessful && SessionSearch.IsValid())
		{
			for (const FOnlineSessionSearchResult& Result : SessionSearch->SearchResults)
			{
				FString FoundPartyId;
				FString FoundLobbyKind;
				Result.Session.SessionSettings.Get(PartyIdKey, FoundPartyId);
				Result.Session.SessionSettings.Get(LobbyKindKey, FoundLobbyKind);
				if (FoundPartyId == PendingPartyId && FoundLobbyKind == TEXT("Party"))
				{
					JoinSessionCompleteHandle = SessionInterface->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateUObject(this, &ThisClass::HandleJoinSessionComplete));
					if (SessionInterface->JoinSession(0, PartySessionName, Result))
					{
						SessionSearch.Reset();
						return;
					}
					SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
				}
			}
		}
		SessionSearch.Reset();
		PendingPartyId.Reset();
		OnMatchmakingFailed.Broadcast(TEXT("Steam 파티 Lobby를 찾지 못했습니다."));
		return;
	}
	const int32 RequiredConnections = FMath::Max(1, PlayerToParty.Contains(MakeLocalPlayerId()) && Parties.Contains(LocalPartyId) ? Parties.FindChecked(LocalPartyId).Members.Num() : 1);
	if (bWasSuccessful && SessionSearch.IsValid())
	{
		// 들어갈 수 있는 로비 중 실제 인원이 가장 많은 곳(같으면 로비 ID가 작은 곳)에 참가해 한 로비로 모이게 한다.
		const FOnlineSessionSearchResult* BestResult = nullptr;
		int32 BestMembers = 0;
		uint64 BestLobbyId = 0;
		for (const FOnlineSessionSearchResult& Result : SessionSearch->SearchResults)
		{
			bool bIsMatchmakingLobby = false;
			FString FoundMatchState;
			FString FoundQueueId;
			FString FoundRulesVersion;
			Result.Session.SessionSettings.Get(MatchmakingSessionKey, bIsMatchmakingLobby);
			Result.Session.SessionSettings.Get(LobbyMatchStateKey, FoundMatchState);
			Result.Session.SessionSettings.Get(MatchQueueIdKey, FoundQueueId);
			Result.Session.SessionSettings.Get(MatchRulesVersionKey, FoundRulesVersion);
			const int32 FoundMembers = GetSearchResultMemberCount(Result);
			const int32 OpenSlots = Result.Session.SessionSettings.NumPublicConnections - FoundMembers;
			if (!bIsMatchmakingLobby || FoundQueueId != ActiveQueueDefinition.QueueId.ToString() || FoundRulesVersion != LexToString(ActiveQueueDefinition.RulesVersion) || FoundMatchState != TEXT("LobbyWaiting") || FoundMembers <= 0 || OpenSlots < RequiredConnections)
			{
				continue;
			}
			const uint64 FoundLobbyId = FCString::Strtoui64(*Result.GetSessionIdStr(), nullptr, 10);
			if (!BestResult || FoundMembers > BestMembers || (FoundMembers == BestMembers && FoundLobbyId < BestLobbyId))
			{
				BestResult = &Result;
				BestMembers = FoundMembers;
				BestLobbyId = FoundLobbyId;
			}
		}

		if (BestResult)
		{
			JoinSessionCompleteHandle = SessionInterface->AddOnJoinSessionCompleteDelegate_Handle(
				FOnJoinSessionCompleteDelegate::CreateUObject(this, &ThisClass::HandleJoinSessionComplete));
			if (SessionInterface->JoinSession(0, MatchSessionName, *BestResult))
			{
				LobbyOwnerId = BestResult->Session.OwningUserId.IsValid() ? BestResult->Session.OwningUserId->ToString() : FString();
				SessionSearch.Reset();
				SearchRetryCount = 0;
				return;
			}
			SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
			if (SearchRetryCount < MaxLobbySearchRetries)
			{
				++SearchRetryCount;
				SessionSearch.Reset();
				BeginLobbySearchOrCreate();
				return;
			}
		}
	}
	SessionSearch.Reset();
	if (SearchRetryCount < MaxLobbySearchRetries)
	{
		++SearchRetryCount;
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(LobbySearchRetryTimerHandle, this, &ThisClass::BeginLobbySearchOrCreate, FMath::FRandRange(LobbySearchRetryMinSeconds, LobbySearchRetryMaxSeconds), false);
			return;
		}
	}
	SearchRetryCount = 0;

	FOnlineSessionSettings Settings;
	Settings.NumPublicConnections = ActiveQueueDefinition.PlayerCount;
	Settings.NumPrivateConnections = 0;
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = true;
	Settings.bAllowJoinViaPresence = true;
	Settings.bUsesPresence = true;
	Settings.bUseLobbiesIfAvailable = true;
	Settings.Set(MatchmakingSessionKey, true, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	Settings.Set(MatchQueueIdKey, ActiveQueueDefinition.QueueId.ToString(), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	Settings.Set(MatchRulesVersionKey, LexToString(ActiveQueueDefinition.RulesVersion), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	Settings.Set(LobbyKindKey, FString(TEXT("Match")), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	Settings.Set(PartyIdKey, LocalPartyId, EOnlineDataAdvertisementType::ViaOnlineService);
	Settings.Set(PartyLeaderKey, PlayerPartyLeaderId.FindRef(MakeLocalPlayerId()), EOnlineDataAdvertisementType::ViaOnlineService);
	Settings.Set(LobbyMatchStateKey, FString(TEXT("LobbyWaiting")), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);

	CreateSessionCompleteHandle = SessionInterface->AddOnCreateSessionCompleteDelegate_Handle(
		FOnCreateSessionCompleteDelegate::CreateUObject(this, &ThisClass::HandleCreateSessionComplete));
	bCreateSessionInFlight = true;
	if (!SessionInterface->CreateSession(0, MatchSessionName, Settings))
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
		bCreateSessionInFlight = false;
		OnMatchmakingFailed.Broadcast(TEXT("Steam Lobby 생성에 실패했습니다."));
		CancelMatchmaking(MakeLocalPlayerId());
	}
}

void UNF_MatchmakingSubsystem::HandleSessionInviteAccepted(const bool bWasSuccessful, const int32 LocalUserNum, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& InviteResult)
{
	if (bCompletionCleanupPending || bCompletionCleanupFailed) return;
	if (!bWasSuccessful || !SessionInterface.IsValid())
	{
		OnMatchmakingFailed.Broadcast(TEXT("Steam 초대를 확인하지 못했습니다."));
		return;
	}
	FString LobbyKind;
	bCompletionHandled = false;
	FString PartyId;
	FString PartyLeaderId;
	InviteResult.Session.SessionSettings.Get(LobbyKindKey, LobbyKind);
	InviteResult.Session.SessionSettings.Get(PartyIdKey, PartyId);
	InviteResult.Session.SessionSettings.Get(PartyLeaderKey, PartyLeaderId);
	const FName TargetSessionName = LobbyKind == TEXT("Party") ? PartySessionName : MatchSessionName;
	if (LobbyKind != TEXT("Party") && LobbyKind != TEXT("Match"))
	{
		OnMatchmakingFailed.Broadcast(TEXT("Steam 초대에 로비 유형 정보가 없습니다."));
		return;
	}
	if (TargetSessionName == MatchSessionName)
	{
		FString InvitedMatchState;
		FString InvitedQueueId;
		FString InvitedRulesVersion;
		InviteResult.Session.SessionSettings.Get(LobbyMatchStateKey, InvitedMatchState);
		InviteResult.Session.SessionSettings.Get(MatchQueueIdKey, InvitedQueueId);
		InviteResult.Session.SessionSettings.Get(MatchRulesVersionKey, InvitedRulesVersion);
		const FName QueueId(*InvitedQueueId);
		const FNFMatchQueueDefinition* QueueDefinition = MatchQueueDefinitions.Find(QueueId);
		if (!QueueDefinition || QueueDefinition->RulesVersion != FCString::Atoi(*InvitedRulesVersion))
		{
			OnMatchmakingFailed.Broadcast(TEXT("초대받은 매치 대기열 규칙을 현재 클라이언트에서 찾지 못했습니다."));
			return;
		}
		ActiveQueueDefinition = *QueueDefinition;
		if (InvitedMatchState != TEXT("LobbyWaiting") || InviteResult.Session.NumOpenPublicConnections <= 0)
		{
			OnMatchmakingFailed.Broadcast(TEXT("매치 Lobby가 이미 시작 준비 중이거나 빈 자리가 없습니다."));
			return;
		}
	}
	if (SessionInterface->GetNamedSession(TargetSessionName))
	{
		return;
	}
	if (TargetSessionName == MatchSessionName && MatchState == ENFMatchState::Ended)
	{
		MatchQueueStartUtc = LexToString(FDateTime::UtcNow().ToUnixTimestamp());
	}

	if (TargetSessionName == PartySessionName)
	{
		PendingPartyId = PartyId;
		PendingPartyLeaderId = PartyLeaderId;
	}
	else
	{
		const uint64 PartyLobbyId = GetSteamLobbyId(SessionInterface, PartySessionName);
		if (PartyLobbyId == 0)
		{
			OnMatchmakingFailed.Broadcast(TEXT("매치 초대 처리 중 파티 Lobby가 연결되어 있지 않습니다."));
			return;
		}
		PartyId = GetSteamLobbyData(PartyLobbyId, "NF_PARTY_ID");
		PartyLeaderId = GetSteamLobbyData(PartyLobbyId, "NF_PARTY_LEADER");
		MatchQueueStartUtc = GetSteamLobbyData(PartyLobbyId, "NF_PARTY_QUEUE_START_UTC");
		if (PartyId.IsEmpty() || PartyLeaderId.IsEmpty())
		{
			OnMatchmakingFailed.Broadcast(TEXT("현재 Steam 파티 정보를 읽지 못했습니다."));
			return;
		}
		if (MatchQueueStartUtc.IsEmpty())
		{
			OnMatchmakingFailed.Broadcast(TEXT("파티 리더가 아직 매칭을 시작하지 않았습니다."));
			return;
		}
		bJoiningPartyMatchInvite = true;
		LobbyOwnerId = InviteResult.Session.OwningUserId.IsValid() ? InviteResult.Session.OwningUserId->ToString() : FString();
		const FString LocalId = MakeLocalPlayerId();
		FNFMatchQueueEntry PartyQueueEntry;
		PartyQueueEntry.QueueId = ActiveQueueDefinition.QueueId;
		PartyQueueEntry.PartyId = PartyId.IsEmpty() ? LocalId : PartyId;
		PartyQueueEntry.PartyLeaderId = PartyLeaderId.IsEmpty() ? LocalId : PartyLeaderId;
		PartyQueueEntry.PlayerIds.Add(LocalId);
		const int64 QueueStartTimestamp = FCString::Atoi64(*MatchQueueStartUtc);
		const FDateTime QueueStartTime = FDateTime::FromUnixTimestamp(QueueStartTimestamp);
		const double RemainingSeconds = (QueueStartTime + FTimespan::FromSeconds(ActiveQueueDefinition.QueueTimeoutSeconds) - FDateTime::UtcNow()).GetTotalSeconds();
		if (RemainingSeconds <= 0.0)
		{
			bJoiningPartyMatchInvite = false;
			OnMatchmakingFailed.Broadcast(TEXT("파티 매치 초대가 수락되기 전에 대기 시간 3분이 지났습니다."));
			return;
		}
		PartyQueueEntry.QueueJoinTimes.Add(QueueStartTime);
		QueueEntries.Add(MoveTemp(PartyQueueEntry));
		LocalPartyId = PartyId;
		PlayerPartyId.Add(LocalId, PartyId);
		PlayerPartyLeaderId.Add(LocalId, PartyLeaderId);
		PlayerQueueJoinTime.Add(LocalId, QueueStartTime);
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(QueueTimeoutTimerHandle, this, &ThisClass::HandleQueueTimeout, static_cast<float>(RemainingSeconds), false);
		}
		QueueDeadline = QueueStartTime + FTimespan::FromSeconds(ActiveQueueDefinition.QueueTimeoutSeconds);
		SetMatchState(ENFMatchState::Queueing);
		RecalculateQueue();
		if (MatchState == ENFMatchState::ServerPreparing)
		{
			bJoiningPartyMatchInvite = false;
			return;
		}
	}

	JoinSessionCompleteHandle = SessionInterface->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateUObject(this, &ThisClass::HandleJoinSessionComplete));
	if (!SessionInterface->JoinSession(LocalUserNum, TargetSessionName, InviteResult))
	{
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
		OnMatchmakingFailed.Broadcast(TEXT("Steam 초대 로비에 참가하지 못했습니다."));
		if (TargetSessionName == MatchSessionName) CancelMatchmaking(MakeLocalPlayerId());
	}
}

void UNF_MatchmakingSubsystem::PublishCurrentLobbyMemberData(FName SessionName, const FString& QueueStartUtc)
{
	const uint64 LobbyId = GetSteamLobbyId(SessionInterface, SessionName);
	const FString LocalPlayerId = MakeLocalPlayerId();
	const FString PartyId = LocalPartyId.IsEmpty() ? PlayerPartyId.FindRef(LocalPlayerId) : LocalPartyId;
	FString PartyLeaderId = PlayerPartyLeaderId.FindRef(LocalPlayerId);
	if (PartyLeaderId.IsEmpty())
	{
		PartyLeaderId = PendingPartyLeaderId.IsEmpty() ? LocalPlayerId : PendingPartyLeaderId;
	}
	if (SessionName == PartySessionName)
	{
		SetSteamLobbyData(LobbyId, "NF_PARTY_ID", PartyId);
		SetSteamLobbyData(LobbyId, "NF_PARTY_LEADER", PartyLeaderId);
		SetSteamLobbyData(LobbyId, "NF_LOBBY_KIND", TEXT("Party"));
	}
	else if (SessionName == MatchSessionName && bIsLobbyLeader)
	{
		SetSteamLobbyData(LobbyId, "NF_MATCHMAKING", TEXT("1"));
		SetSteamLobbyData(LobbyId, "NF_LOBBY_KIND", TEXT("Match"));
		SetSteamLobbyData(LobbyId, LobbyMatchStateKey, TEXT("LobbyWaiting"));
		SetSteamLobbyData(LobbyId, LobbyQueueIdKey, ActiveQueueDefinition.QueueId.ToString());
	}
	if (LobbyId != 0 && SteamMatchmaking())
	{
		SteamMatchmaking()->SetLobbyMemberData(CSteamID(LobbyId), MemberPartyIdKey, TCHAR_TO_UTF8(*PartyId));
		SteamMatchmaking()->SetLobbyMemberData(CSteamID(LobbyId), MemberPartyLeaderKey, TCHAR_TO_UTF8(*PartyLeaderId));
		if (!QueueStartUtc.IsEmpty())
		{
			SteamMatchmaking()->SetLobbyMemberData(CSteamID(LobbyId), MemberQueueStartKey, TCHAR_TO_UTF8(*QueueStartUtc));
		}
	}
}

void UNF_MatchmakingSubsystem::InvitePartyMembersToMatchLobby()
{
	if (!SessionInterface.IsValid() || LocalPartyId.IsEmpty() || !SessionInterface->GetNamedSession(MatchSessionName))
	{
		return;
	}
	const FPartyRecord* Party = Parties.Find(LocalPartyId);
	if (!Party || Party->LeaderId != MakeLocalPlayerId())
	{
		return;
	}
	IOnlineSubsystem* OnlineSubsystem = Online::GetSubsystem(GetWorld());
	const IOnlineIdentityPtr Identity = OnlineSubsystem ? OnlineSubsystem->GetIdentityInterface() : nullptr;
	if (!Identity.IsValid())
	{
		return;
	}
	for (const FString& MemberId : Party->Members)
	{
		if (MemberId == Party->LeaderId)
		{
			continue;
		}
		const FUniqueNetIdPtr FriendId = Identity->CreateUniquePlayerId(MemberId);
		if (FriendId.IsValid())
		{
			SessionInterface->SendSessionInviteToFriend(0, MatchSessionName, *FriendId);
		}
	}
}

void UNF_MatchmakingSubsystem::RefreshPartyRoster()
{
	if (bCompletionHandled) return;
	const uint64 PartyLobbyId = GetSteamLobbyId(SessionInterface, PartySessionName);
	FPartyRecord* Party = Parties.Find(LocalPartyId);
	if (!Party || PartyLobbyId == 0 || !SteamMatchmaking())
	{
		return;
	}
	const TArray<FString> PreviousMembers = Party->Members;
	TArray<FString> CurrentMembers;
	for (int32 MemberIndex = 0; MemberIndex < SteamMatchmaking()->GetNumLobbyMembers(CSteamID(PartyLobbyId)); ++MemberIndex)
	{
		const FString MemberId = LexToString(SteamMatchmaking()->GetLobbyMemberByIndex(CSteamID(PartyLobbyId), MemberIndex).ConvertToUint64());
		CurrentMembers.Add(MemberId);
		PlayerToParty.Add(MemberId, LocalPartyId);
		PlayerPartyId.Add(MemberId, LocalPartyId);
		PlayerPartyLeaderId.Add(MemberId, Party->LeaderId);
	}
	for (const FString& PreviousMember : PreviousMembers)
	{
		if (!CurrentMembers.Contains(PreviousMember) && (MatchState == ENFMatchState::Queueing || MatchState == ENFMatchState::LobbyWaiting))
		{
			const uint64 MatchLobbyId = GetSteamLobbyId(SessionInterface, MatchSessionName);
			if (Party->LeaderId == MakeLocalPlayerId()) SetSteamLobbyData(MatchLobbyId, LobbyPartyCanceledKey, LocalPartyId);
			OnMatchmakingFailed.Broadcast(TEXT("파티원이 이탈하여 파티 전체를 대기열에서 제거했습니다."));
			CancelMatchmaking(MakeLocalPlayerId());
			return;
		}
	}
	if (!CurrentMembers.Contains(Party->LeaderId))
	{
		if (MatchState == ENFMatchState::Queueing || MatchState == ENFMatchState::LobbyWaiting)
		{
			SetSteamLobbyData(GetSteamLobbyId(SessionInterface, MatchSessionName), LobbyPartyCanceledKey, LocalPartyId);
			OnMatchmakingFailed.Broadcast(TEXT("파티 리더가 나가 파티 매칭을 취소했습니다."));
			CancelMatchmaking(MakeLocalPlayerId());
		}
		else
		{
			for (const FString& MemberId : PreviousMembers) PlayerToParty.Remove(MemberId);
			Parties.Remove(LocalPartyId);
			LocalPartyId.Reset();
			if (SessionInterface.IsValid()) SessionInterface->DestroySession(PartySessionName);
		}
		return;
	}
	Party->Members = MoveTemp(CurrentMembers);
}

void UNF_MatchmakingSubsystem::SyncMatchLobbyOwner(const uint64 LobbyId)
{
	if (LobbyId == 0 || !SteamMatchmaking() || !SteamUser()) return;
	const CSteamID OwnerSteamId = SteamMatchmaking()->GetLobbyOwner(CSteamID(LobbyId));
	if (!OwnerSteamId.IsValid()) return;
	const FString CurrentOwnerId = LexToString(OwnerSteamId.ConvertToUint64());
	if (CurrentOwnerId == LobbyOwnerId) return;

	const bool bWasLobbyLeader = bIsLobbyLeader;
	LobbyOwnerId = CurrentOwnerId;
	bIsLobbyLeader = OwnerSteamId == SteamUser()->GetSteamID();
	UE_LOG(LogProject_NF, Display, TEXT("[Matchmaking] Match lobby owner changed to %s (local is owner: %s)."),
		*LobbyOwnerId, bIsLobbyLeader ? TEXT("true") : TEXT("false"));

	if (bIsLobbyLeader && !bWasLobbyLeader)
	{
		// 이전 소유자가 대기 상태를 게시하기 전에 나갔을 수 있으므로 대기 상태를 다시 게시한다.
		// 8인 확정·팀 편성·서버 주소 게시는 bIsLobbyLeader 기준으로 동작하므로 이후 갱신에서 자연스럽게 이어받는다.
		if (GetSteamLobbyData(LobbyId, LobbyMatchStateKey).IsEmpty())
		{
			SetSteamLobbyData(LobbyId, LobbyMatchStateKey, TEXT("LobbyWaiting"));
		}
	}
}

void UNF_MatchmakingSubsystem::RefreshLobbyPlayerCount()
{
	if (bCompletionHandled) return;
	if (!SessionInterface.IsValid())
	{
		return;
	}
	const FNamedOnlineSession* NamedSession = SessionInterface->GetNamedSession(MatchSessionName);
	if (!NamedSession)
	{
		return;
	}

	const uint64 LobbyId = GetSteamLobbyId(SessionInterface, MatchSessionName);
	if (LobbyId == 0 || !SteamMatchmaking())
	{
		return;
	}
	RefreshPartyRoster();
	if (MatchState == ENFMatchState::Canceled) return;
	if (MatchState == ENFMatchState::Queueing || MatchState == ENFMatchState::LobbyWaiting)
	{
		const int64 RemainingSeconds = (QueueDeadline - FDateTime::UtcNow()).GetTotalSeconds();
		if (RemainingSeconds <= 0)
		{
			OnMatchmakingFailed.Broadcast(FString::Printf(TEXT("대기 시작 후 %d분이 지나 매칭을 취소했습니다."), ActiveQueueDefinition.QueueTimeoutSeconds / 60));
			CancelMatchmaking(MakeLocalPlayerId());
			return;
		}
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(QueueTimeoutTimerHandle, this, &ThisClass::HandleQueueTimeout, static_cast<float>(RemainingSeconds), false);
		}
	}
	// 소유자가 바뀌었으면 취소하지 않고 승계한다. 아래 이탈 파티 처리와 8인 확정은 새 소유자가 이어서 맡는다.
	if (MatchState == ENFMatchState::Queueing || MatchState == ENFMatchState::LobbyWaiting)
	{
		SyncMatchLobbyOwner(LobbyId);
		// 검색하는 쪽이 실제 인원을 알 수 있게 방장이 게시한다(엔진 검색 결과의 빈자리 수는 갱신되지 않는다).
		// 값이 바뀔 때만 써서 멤버들에게 불필요한 로비 갱신 알림이 가지 않게 한다.
		if (bIsLobbyLeader)
		{
			const FString MemberCount = FString::FromInt(SteamMatchmaking()->GetNumLobbyMembers(CSteamID(LobbyId)));
			if (GetSteamLobbyData(LobbyId, LobbyMemberCountKey) != MemberCount)
			{
				SetSteamLobbyData(LobbyId, LobbyMemberCountKey, MemberCount);
			}
		}
	}
	TSet<FString> CurrentMatchMembers;
	for (int32 MemberIndex = 0; MemberIndex < SteamMatchmaking()->GetNumLobbyMembers(CSteamID(LobbyId)); ++MemberIndex)
	{
		CurrentMatchMembers.Add(LexToString(SteamMatchmaking()->GetLobbyMemberByIndex(CSteamID(LobbyId), MemberIndex).ConvertToUint64()));
	}
	for (const FString& PreviousMember : PreviousMatchMembers)
	{
		if (!CurrentMatchMembers.Contains(PreviousMember))
		{
			if (const FString* DepartingPartyId = MatchMemberPartyIds.Find(PreviousMember))
			{
				if (bIsLobbyLeader) SetSteamLobbyData(LobbyId, LobbyPartyCanceledKey, *DepartingPartyId);
			}
		}
	}
	PreviousMatchMembers = MoveTemp(CurrentMatchMembers);
	QueuedPlayerCount = FMath::Clamp(SteamMatchmaking()->GetNumLobbyMembers(CSteamID(LobbyId)), 0, ActiveQueueDefinition.PlayerCount);
	OnQueueCountChanged.Broadcast(QueuedPlayerCount, ActiveQueueDefinition.PlayerCount);
	MatchMemberPartyIds.Reset();
	if (LobbyId != 0 && SteamMatchmaking())
	{
		for (int32 MemberIndex = 0; MemberIndex < SteamMatchmaking()->GetNumLobbyMembers(CSteamID(LobbyId)); ++MemberIndex)
		{
			const CSteamID SteamMemberId = SteamMatchmaking()->GetLobbyMemberByIndex(CSteamID(LobbyId), MemberIndex);
			const FString MemberId = LexToString(SteamMemberId.ConvertToUint64());
			const FString PartyId = GetSteamLobbyMemberData(LobbyId, SteamMemberId.ConvertToUint64(), MemberPartyIdKey);
			if (!PartyId.IsEmpty()) MatchMemberPartyIds.Add(MemberId, PartyId);
			const FString MemberCancelPartyId = GetSteamLobbyMemberData(LobbyId, SteamMemberId.ConvertToUint64(), MemberCanceledPartyKey);
			if (bIsLobbyLeader && !MemberCancelPartyId.IsEmpty()) SetSteamLobbyData(LobbyId, LobbyPartyCanceledKey, MemberCancelPartyId);
		}
	}
	const FString CanceledPartyId = GetSteamLobbyData(LobbyId, LobbyPartyCanceledKey);
	if (!CanceledPartyId.IsEmpty() && CanceledPartyId == LocalPartyId && (MatchState == ENFMatchState::Queueing || MatchState == ENFMatchState::LobbyWaiting))
	{
		OnMatchmakingFailed.Broadcast(TEXT("파티원이 대기열을 떠나 파티 전체를 취소했습니다."));
		CancelMatchmaking(MakeLocalPlayerId());
		return;
	}
	if (LobbyId != 0 && SteamMatchmaking())
	{
		for (int32 MemberIndex = 0; MemberIndex < SteamMatchmaking()->GetNumLobbyMembers(CSteamID(LobbyId)); ++MemberIndex)
		{
			const CSteamID SteamMemberId = SteamMatchmaking()->GetLobbyMemberByIndex(CSteamID(LobbyId), MemberIndex);
			const FString MemberCanceledPartyId = GetSteamLobbyMemberData(LobbyId, SteamMemberId.ConvertToUint64(), MemberCanceledPartyKey);
			if (!MemberCanceledPartyId.IsEmpty() && MemberCanceledPartyId == LocalPartyId && (MatchState == ENFMatchState::Queueing || MatchState == ENFMatchState::LobbyWaiting))
			{
				if (bIsLobbyLeader) SetSteamLobbyData(LobbyId, LobbyPartyCanceledKey, MemberCanceledPartyId);
				OnMatchmakingFailed.Broadcast(TEXT("파티원이 대기열을 떠나 파티 전체를 취소했습니다."));
				CancelMatchmaking(MakeLocalPlayerId());
				return;
			}
		}
	}
	if (QueuedPlayerCount >= ActiveQueueDefinition.PlayerCount)
	{
		if (bIsLobbyLeader && !bMatchLobbyAdmissionClosed)
		{
			const bool bSteamLobbyClosed = SteamMatchmaking()->SetLobbyJoinable(CSteamID(LobbyId), false);
			if (!bSteamLobbyClosed)
			{
				UE_LOG(LogProject_NF, Warning, TEXT("Steam refused to close the full match lobby to new members."));
			}
			FOnlineSessionSettings ClosedSettings = NamedSession->SessionSettings;
			ClosedSettings.bAllowJoinInProgress = false;
			ClosedSettings.bAllowJoinViaPresence = false;
			ClosedSettings.bShouldAdvertise = false;
			const bool bSessionUpdateStarted = SessionInterface->UpdateSession(MatchSessionName, ClosedSettings, true);
			if (!bSessionUpdateStarted)
			{
				UE_LOG(LogProject_NF, Warning, TEXT("Failed to update the full match session to reject new members."));
			}
			bMatchLobbyAdmissionClosed = bSteamLobbyClosed || bSessionUpdateStarted;
		}
		if (!bTeamsAssigned && bIsLobbyLeader)
		{
			TArray<FNFQueuedPlayer> MatchRoster;
			const uint64 CurrentLobbyId = GetSteamLobbyId(SessionInterface, MatchSessionName);
			if (CurrentLobbyId == 0 || !SteamMatchmaking())
			{
				return;
			}
			for (int32 MemberIndex = 0; MemberIndex < SteamMatchmaking()->GetNumLobbyMembers(CSteamID(CurrentLobbyId)); ++MemberIndex)
			{
				const CSteamID SteamMemberId = SteamMatchmaking()->GetLobbyMemberByIndex(CSteamID(CurrentLobbyId), MemberIndex);
				const FString PlayerId = LexToString(SteamMemberId.ConvertToUint64());
				const FString PartyId = GetSteamLobbyMemberData(CurrentLobbyId, SteamMemberId.ConvertToUint64(), MemberPartyIdKey);
				const FString PartyLeaderId = GetSteamLobbyMemberData(CurrentLobbyId, SteamMemberId.ConvertToUint64(), MemberPartyLeaderKey);
				const FString QueueStartUtc = GetSteamLobbyMemberData(CurrentLobbyId, SteamMemberId.ConvertToUint64(), MemberQueueStartKey);
				if (PlayerId.IsEmpty() || PartyId.IsEmpty() || PartyLeaderId.IsEmpty() || QueueStartUtc.IsEmpty())
				{
					return;
				}
				const int64 QueueStartTimestamp = FCString::Atoi64(*QueueStartUtc);
				if (QueueStartTimestamp <= 0 || FDateTime::FromUnixTimestamp(QueueStartTimestamp) + FTimespan::FromSeconds(ActiveQueueDefinition.QueueTimeoutSeconds) <= FDateTime::UtcNow())
				{
					OnMatchmakingFailed.Broadcast(FString::Printf(TEXT("참가자별 %d분 대기 시간이 만료되어 매칭을 취소했습니다."), ActiveQueueDefinition.QueueTimeoutSeconds / 60));
					CancelMatchmaking(MakeLocalPlayerId());
					return;
				}
				FNFQueuedPlayer& Player = MatchRoster.AddDefaulted_GetRef();
				Player.PlayerId = PlayerId;
				Player.PartyId = PartyId;
				Player.PartyLeaderId = PartyLeaderId;
			}
			TArray<FNFMatchTeamAssignment> Teams;
			if (!NF_AssignMatchTeams(ActiveQueueDefinition, MatchRoster, Teams))
			{
				OnMatchmakingFailed.Broadcast(TEXT("Steam Lobby의 8인 명단 또는 파티 정보가 유효하지 않아 매칭을 취소했습니다."));
				CancelMatchmaking(MakeLocalPlayerId());
				return;
			}
			bTeamsAssigned = true;
			if (!SetSteamLobbyData(CurrentLobbyId, LobbyMatchTeamsKey, SerializeTeams(Teams)) || !SetSteamLobbyData(CurrentLobbyId, LobbyMatchStateKey, TEXT("ServerPreparing")))
			{
				bTeamsAssigned = false;
				OnMatchmakingFailed.Broadcast(TEXT("매치 팀 편성 결과를 Steam Lobby에 게시하지 못했습니다."));
				CancelMatchmaking(MakeLocalPlayerId());
				return;
			}
			PublishMatchTeamsAssigned(Teams);
		}
		if (bIsLobbyLeader)
		{
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().ClearTimer(QueueTimeoutTimerHandle);
				World->GetTimerManager().ClearTimer(LobbyRefreshTimerHandle);
			}
			SetMatchState(ENFMatchState::ServerPreparing);
		}
		else if (!bTeamsAssigned && GetSteamLobbyData(LobbyId, LobbyMatchStateKey) == TEXT("ServerPreparing"))
		{
			TArray<FNFMatchTeamAssignment> PublishedTeams;
			if (!DeserializeTeams(GetSteamLobbyData(LobbyId, LobbyMatchTeamsKey), ActiveQueueDefinition, PublishedTeams))
			{
				OnMatchmakingFailed.Broadcast(TEXT("매치 Lobby의 팀 편성 정보가 없거나 유효하지 않습니다."));
				CancelMatchmaking(MakeLocalPlayerId());
				return;
			}
			bTeamsAssigned = true;
			PublishMatchTeamsAssigned(PublishedTeams);
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().ClearTimer(QueueTimeoutTimerHandle);
				World->GetTimerManager().ClearTimer(LobbyRefreshTimerHandle);
			}
			SetMatchState(ENFMatchState::ServerPreparing);
		}
	}
	else if (MatchState == ENFMatchState::Queueing)
	{
		SetMatchState(ENFMatchState::LobbyWaiting);
	}
	else if (MatchState == ENFMatchState::ServerPreparing && !bIsLobbyLeader)
	{
		TArray<FNFMatchTeamAssignment> PublishedTeams;
		if (DeserializeTeams(GetSteamLobbyData(GetSteamLobbyId(SessionInterface, MatchSessionName), LobbyMatchTeamsKey), ActiveQueueDefinition, PublishedTeams))
		{
			bTeamsAssigned = true;
			PublishMatchTeamsAssigned(PublishedTeams);
		}
	}

	if (MatchState == ENFMatchState::LobbyWaiting && !bTeamsAssigned && QueuedPlayerCount < ActiveQueueDefinition.PlayerCount)
	{
		TryStartLobbyMergeSearch();
	}
}

void UNF_MatchmakingSubsystem::TryStartLobbyMergeSearch()
{
	if (bMovingToMergeLobby || MergeSearch.IsValid() || !SessionInterface.IsValid() || bCompletionHandled)
	{
		return;
	}
	// 파티원은 같이 움직여야 하므로 혼자 옮기지 않는다. 다른 솔로들이 이 로비로 모여 온다.
	if (PlayerToParty.Contains(MakeLocalPlayerId()))
	{
		return;
	}
	// 로비 검색(참가 대기 중 재검색 포함)이 진행 중이면 Steam이 두 번째 검색을 거절하므로 기다린다.
	if (FindSessionsCompleteHandle.IsValid() || bCreateSessionInFlight || IsLobbySearchInFlight())
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (Now < NextLobbyMergeSearchTime)
	{
		return;
	}
	NextLobbyMergeSearchTime = Now + FMath::FRandRange(LobbyMergeSearchMinSeconds, LobbyMergeSearchMaxSeconds);

	MergeSearch = MakeShared<FOnlineSessionSearch>();
	MergeSearch->bIsLanQuery = false;
	MergeSearch->MaxSearchResults = 100;
	MergeSearch->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
	MergeSearch->QuerySettings.Set(MatchmakingSessionKey, true, EOnlineComparisonOp::Equals);
	MergeSearch->QuerySettings.Set(MatchQueueIdKey, ActiveQueueDefinition.QueueId.ToString(), EOnlineComparisonOp::Equals);
	MergeSearch->QuerySettings.Set(MatchRulesVersionKey, LexToString(ActiveQueueDefinition.RulesVersion), EOnlineComparisonOp::Equals);
	MergeFindSessionsCompleteHandle = SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &ThisClass::HandleLobbyMergeSearchComplete));
	// false(시작 실패)이거나, true여도 Steam이 진행 중인 다른 검색 때문에 무시했으면(상태가 그대로) 다음 주기에 다시 한다.
	if (!SessionInterface->FindSessions(0, MergeSearch.ToSharedRef()) || !IsSearchRunning(MergeSearch))
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(MergeFindSessionsCompleteHandle);
		MergeSearch.Reset();
	}
}

void UNF_MatchmakingSubsystem::HandleLobbyMergeSearchComplete(bool bWasSuccessful)
{
	if (!SessionInterface.IsValid())
	{
		return;
	}
	// 다른 검색이 끝난 알림이면 내 합치기 검색이 끝날 때까지 기다린다.
	if (IsSearchRunning(MergeSearch))
	{
		return;
	}
	SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(MergeFindSessionsCompleteHandle);
	const TSharedPtr<FOnlineSessionSearch> CompletedSearch = MergeSearch;
	MergeSearch.Reset();
	if (!bWasSuccessful || !CompletedSearch.IsValid() || bCompletionHandled || bMovingToMergeLobby || bTeamsAssigned
		|| MatchState != ENFMatchState::LobbyWaiting || PlayerToParty.Contains(MakeLocalPlayerId()) || !SteamMatchmaking())
	{
		return;
	}

	const uint64 CurrentLobbyId = GetSteamLobbyId(SessionInterface, MatchSessionName);
	if (CurrentLobbyId == 0 || GetSteamLobbyData(CurrentLobbyId, LobbyMatchStateKey) != TEXT("LobbyWaiting"))
	{
		return;
	}
	const int32 CurrentMembers = SteamMatchmaking()->GetNumLobbyMembers(CSteamID(CurrentLobbyId));
	if (CurrentMembers <= 0 || CurrentMembers >= ActiveQueueDefinition.PlayerCount)
	{
		return;
	}

	// 더 큰 로비로만 옮긴다. 크기가 같으면 로비 ID가 작은 쪽으로 모아 두 로비가 서로 엇갈려 옮기지 않게 한다.
	const FOnlineSessionSearchResult* BestTarget = nullptr;
	int32 BestMembers = CurrentMembers;
	uint64 BestLobbyId = CurrentLobbyId;
	for (const FOnlineSessionSearchResult& Result : CompletedSearch->SearchResults)
	{
		const uint64 FoundLobbyId = FCString::Strtoui64(*Result.GetSessionIdStr(), nullptr, 10);
		if (FoundLobbyId == 0 || FoundLobbyId == CurrentLobbyId)
		{
			continue;
		}
		bool bIsMatchmakingLobby = false;
		FString FoundMatchState;
		FString FoundQueueId;
		FString FoundRulesVersion;
		Result.Session.SessionSettings.Get(MatchmakingSessionKey, bIsMatchmakingLobby);
		Result.Session.SessionSettings.Get(LobbyMatchStateKey, FoundMatchState);
		Result.Session.SessionSettings.Get(MatchQueueIdKey, FoundQueueId);
		Result.Session.SessionSettings.Get(MatchRulesVersionKey, FoundRulesVersion);
		if (!bIsMatchmakingLobby || FoundQueueId != ActiveQueueDefinition.QueueId.ToString()
			|| FoundRulesVersion != LexToString(ActiveQueueDefinition.RulesVersion) || FoundMatchState != TEXT("LobbyWaiting"))
		{
			continue;
		}
		const int32 FoundMembers = GetSearchResultMemberCount(Result);
		if (FoundMembers <= 0 || FoundMembers >= Result.Session.SessionSettings.NumPublicConnections)
		{
			continue;
		}
		const bool bLarger = FoundMembers > BestMembers;
		const bool bSameSizeLowerId = FoundMembers == BestMembers && FoundLobbyId < BestLobbyId;
		if (bLarger || bSameSizeLowerId)
		{
			BestTarget = &Result;
			BestMembers = FoundMembers;
			BestLobbyId = FoundLobbyId;
		}
	}
	if (!BestTarget)
	{
		return;
	}

	UE_LOG(LogProject_NF, Display, TEXT("[Matchmaking] Merging lobby %llu (%d players) into lobby %llu (%d players)."),
		CurrentLobbyId, CurrentMembers, BestLobbyId, BestMembers);
	PendingMergeTarget = MakeShared<FOnlineSessionSearchResult>(*BestTarget);
	bMovingToMergeLobby = true;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LobbyRefreshTimerHandle);
	}
	// 새 로비 기준으로 다시 센다. 방장 역할은 남은 멤버에게 Steam이 넘긴다.
	const bool bWasLobbyLeader = bIsLobbyLeader;
	bIsLobbyLeader = false;
	bMatchLobbyAdmissionClosed = false;
	PreviousMatchMembers.Reset();
	MatchMemberPartyIds.Reset();
	SearchRetryCount = 0;
	if (DestroySessionCompleteHandle.IsValid())
	{
		SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
	}
	DestroySessionCompleteHandle = SessionInterface->AddOnDestroySessionCompleteDelegate_Handle(
		FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::HandleDestroySessionComplete));
	if (!SessionInterface->DestroySession(MatchSessionName))
	{
		SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
		bMovingToMergeLobby = false;
		PendingMergeTarget.Reset();
		bIsLobbyLeader = bWasLobbyLeader;
		RefreshLobbyPlayerCount();
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(LobbyRefreshTimerHandle, this, &ThisClass::RefreshLobbyPlayerCount, 1.0f, true);
		}
	}
}

void UNF_MatchmakingSubsystem::ResetLobbyMergeState()
{
	if (SessionInterface.IsValid() && MergeSearch.IsValid())
	{
		// Steam 로비 검색은 취소되지 않는다(CancelFindSessions를 부르면 이후 검색이 꼬인다). 결과만 버린다.
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(MergeFindSessionsCompleteHandle);
	}
	AbandonSearch(MergeSearch);
	MergeFindSessionsCompleteHandle.Reset();
	PendingMergeTarget.Reset();
	bMovingToMergeLobby = false;
	NextLobbyMergeSearchTime = 0.0;
}

void UNF_MatchmakingSubsystem::AbandonSearch(TSharedPtr<FOnlineSessionSearch>& Search)
{
	if (IsSearchRunning(Search))
	{
		AbandonedSearches.Add(Search);
	}
	Search.Reset();
}

bool UNF_MatchmakingSubsystem::IsLobbySearchInFlight()
{
	// Steam 작업이 끝나면 SearchState가 Done/Failed로 바뀐다.
	AbandonedSearches.RemoveAll([](const TSharedPtr<FOnlineSessionSearch>& Search) { return !IsSearchRunning(Search); });
	return AbandonedSearches.Num() > 0 || IsSearchRunning(SessionSearch) || IsSearchRunning(MergeSearch);
}

void UNF_MatchmakingSubsystem::HandleSessionFailure(const FUniqueNetId& PlayerId, ESessionFailure::Type FailureType)
{
	if (bMovingToMergeLobby)
	{
		return;
	}
	if (MatchState == ENFMatchState::Queueing || MatchState == ENFMatchState::LobbyWaiting)
	{
		OnMatchmakingFailed.Broadcast(TEXT("Steam Lobby 연결이 끊겨 대기열에서 제거되었습니다."));
		CancelMatchmaking(MakeLocalPlayerId());
	}
}

void UNF_MatchmakingSubsystem::CleanupSession()
{
	if (!SessionInterface.IsValid())
	{
		return;
	}
	if (CreateSessionCompleteHandle.IsValid()) SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
	if (FindSessionsCompleteHandle.IsValid()) SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
	if (JoinSessionCompleteHandle.IsValid()) SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
	if (DestroySessionCompleteHandle.IsValid()) SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
	if (SessionParticipantJoinedHandle.IsValid()) SessionInterface->ClearOnSessionParticipantJoinedDelegate_Handle(SessionParticipantJoinedHandle);
	if (SessionParticipantLeftHandle.IsValid()) SessionInterface->ClearOnSessionParticipantLeftDelegate_Handle(SessionParticipantLeftHandle);
	if (SessionFailureHandle.IsValid()) SessionInterface->ClearOnSessionFailureDelegate_Handle(SessionFailureHandle);
	if (SessionUserInviteAcceptedHandle.IsValid()) SessionInterface->ClearOnSessionUserInviteAcceptedDelegate_Handle(SessionUserInviteAcceptedHandle);
}

void UNF_MatchmakingSubsystem::CancelWholeQueuedParty(const FString& PlayerId)
{
	const FString PartyId = PlayerPartyId.FindRef(PlayerId);
	if (PartyId.IsEmpty())
	{
		QueueEntries.RemoveAll([&PlayerId](const FNFMatchQueueEntry& Entry) { return Entry.PlayerIds.Contains(PlayerId); });
		PlayerPartyId.Remove(PlayerId);
		PlayerPartyLeaderId.Remove(PlayerId);
		PlayerQueueJoinTime.Remove(PlayerId);
		RecalculateQueue();
		return;
	}

	QueueEntries.RemoveAll([&PartyId](const FNFMatchQueueEntry& Entry) { return Entry.PartyId == PartyId; });
	for (auto It = PlayerPartyId.CreateIterator(); It; ++It)
	{
		if (It.Value() == PartyId)
		{
			PlayerPartyLeaderId.Remove(It.Key());
			PlayerQueueJoinTime.Remove(It.Key());
			It.RemoveCurrent();
		}
	}
	RecalculateQueue();
}

FString UNF_MatchmakingSubsystem::MakeLocalPlayerId() const
{
	if (IOnlineSubsystem* OnlineSubsystem = Online::GetSubsystem(GetWorld()))
	{
		if (IOnlineIdentityPtr Identity = OnlineSubsystem->GetIdentityInterface())
		{
			if (FUniqueNetIdPtr UserId = Identity->GetUniquePlayerId(0))
			{
				return UserId->ToString();
			}
		}
	}
	return FString();
}
