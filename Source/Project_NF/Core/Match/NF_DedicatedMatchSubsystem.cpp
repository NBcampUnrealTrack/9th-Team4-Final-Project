#include "Core/Match/NF_DedicatedMatchSubsystem.h"

#include "Project_NF.h"
#include "Core/Gamemodes/NF_GameMode.h"
#include "Core/Gamemodes/NF_GameState.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "Core/Match/Lobby/NF_MatchLobbyPlayerController.h"
#include "Core/Match/NF_MatchSettings.h"
#include "GameMapsSettings.h"
#include "Player/State/NF_PlayerState.h"
#include "Player/Controller/NF_PlayerController.h"
#include "TimerManager.h"

namespace
{
	constexpr float ServerExitDelaySeconds = 3.0f;
	const FName DedicatedMatchSessionName = NAME_GameSession;
}

void UNF_DedicatedMatchSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!IsRunningDedicatedServer()) return;

	// GameInstance subsystems initialize before UGameInstance::StartGameInstance reads the default map,
	// so this decides which map the dedicated server boots into when none is given on the command line.
	const FString MatchMapPackage = UNF_MatchSettings::ResolveMatchMapPackageName();
	UGameMapsSettings::SetGameDefaultMap(MatchMapPackage);
	UE_LOG(LogProject_NF, Display,
		TEXT("[MatchSettings] Dedicated server default map set to %s (a map on the command line overrides this)."),
		*MatchMapPackage);
}

void UNF_DedicatedMatchSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DedicatedServerExitTimerHandle);
		World->GetTimerManager().ClearTimer(SessionCleanupTimerHandle);
		if (ANF_GameMode* GameMode = World->GetAuthGameMode<ANF_GameMode>())
		{
			if (GameMode->RequestMatchCompleted.IsBoundToObject(this)) GameMode->RequestMatchCompleted.Unbind();
		}
		if (DestroySessionCompleteHandle.IsValid())
		{
			if (IOnlineSubsystem* OSS = Online::GetSubsystem(World))
			{
				if (IOnlineSessionPtr SessionInterface = OSS->GetSessionInterface(); SessionInterface.IsValid())
				{
					SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
				}
			}
		}
	}
	Super::Deinitialize();
}

bool UNF_DedicatedMatchSubsystem::SubmitTeamAssignments(
	APlayerController* Submitter, const FString& ClaimedPlayerId,
	const TArray<FNFMatchTeamAssignment>& Teams)
{
	UWorld* World = GetWorld();
	ANF_GameMode* GameMode = World ? World->GetAuthGameMode<ANF_GameMode>() : nullptr;
	ANF_GameState* GameState = World ? World->GetGameState<ANF_GameState>() : nullptr;
	if (!World || !GameMode || !GameState || !IsValid(Submitter) || !Submitter->HasAuthority()
		|| GameState->GetMatchPhase() != ENF_MatchPhase::Waiting || bTeamAssignmentsApplied)
	{
		return false;
	}

	// 팀 배정은 이 서버를 연 GameMode의 매치 규칙(8인/2v2/1v1)으로 검증한다.
	const FNFMatchQueueDefinition& Rules = GameMode->GetMatchDefinition();
	FString ValidationError;
	if (!ValidateTeamAssignments(Teams, Rules, ValidationError))
	{
		UE_LOG(LogProject_NF, Warning, TEXT("팀 배정 거절. Queue=%s Reason=%s"),
			*Rules.QueueId.ToString(), *ValidationError);
		return false;
	}

	ANF_PlayerState* SubmitterState = Submitter->GetPlayerState<ANF_PlayerState>();
	if (!IsValid(SubmitterState) || ClaimedPlayerId.IsEmpty())
	{
		return false;
	}

	const FUniqueNetIdRepl& OnlineId = SubmitterState->GetUniqueId();
	if (OnlineId.IsValid() && OnlineId.ToString() != ClaimedPlayerId)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("Rejected claimed lobby ID %s; authenticated ID is %s."),
			*ClaimedPlayerId, *OnlineId.ToString());
		return false;
	}
	if (!OnlineId.IsValid())
	{
		UE_LOG(LogProject_NF, Warning,
			TEXT("No authenticated server ID for this connection; accepting claimed ID %s for this playtest."), *ClaimedPlayerId);
	}

	bool bSubmitterInRoster = false;
	for (const FNFMatchTeamAssignment& Team : Teams)
	{
		for (const FNFQueuedPlayer& Player : Team.Players)
		{
			bSubmitterInRoster |= Player.PlayerId == ClaimedPlayerId;
		}
	}
	if (!bSubmitterInRoster)
	{
		return false;
	}

	const FString Signature = MakeAssignmentSignature(Teams);
	if (ExpectedAssignmentSignature.IsEmpty())
	{
		ExpectedAssignmentSignature = Signature;
		CurrentTeams = Teams;
	}
	else if (ExpectedAssignmentSignature != Signature)
	{
		UE_LOG(LogProject_NF, Error, TEXT("Rejected inconsistent team assignment from %s."), *ClaimedPlayerId);
		return false;
	}

	if (const TWeakObjectPtr<ANF_PlayerState>* ExistingState = SubmittedPlayerStates.Find(ClaimedPlayerId))
	{
		if (ExistingState->Get() != SubmitterState)
		{
			return false;
		}
	}

	SubmittedPlayerIds.Add(ClaimedPlayerId);
	SubmittedPlayerStates.Add(ClaimedPlayerId, SubmitterState);
	TryApplyTeamAssignments();
	return true;
}

bool UNF_DedicatedMatchSubsystem::ValidateTeamAssignments(
	const TArray<FNFMatchTeamAssignment>& Teams, const FNFMatchQueueDefinition& Rules, FString& OutError) const
{
	if (Teams.Num() != Rules.TeamCount)
	{
		OutError = FString::Printf(TEXT("expected %d teams, received %d"), Rules.TeamCount, Teams.Num());
		return false;
	}

	TSet<FString> PlayerIds;
	TMap<FString, TArray<FNFQueuedPlayer>> Parties;
	TMap<FString, int32> PartyTeams;
	for (int32 TeamIndex = 0; TeamIndex < Teams.Num(); ++TeamIndex)
	{
		const FNFMatchTeamAssignment& Team = Teams[TeamIndex];
		if (Team.Players.Num() != Rules.PlayersPerTeam)
		{
			OutError = FString::Printf(TEXT("team %d must have exactly %d players"), TeamIndex + 1, Rules.PlayersPerTeam);
			return false;
		}

		for (const FNFQueuedPlayer& Player : Team.Players)
		{
			if (Player.PlayerId.IsEmpty() || Player.PartyId.IsEmpty() || Player.PartyLeaderId.IsEmpty()
				|| PlayerIds.Contains(Player.PlayerId))
			{
				OutError = TEXT("roster contains an empty identity or duplicate player");
				return false;
			}
			PlayerIds.Add(Player.PlayerId);
			Parties.FindOrAdd(Player.PartyId).Add(Player);

			if (const int32* ExistingTeam = PartyTeams.Find(Player.PartyId))
			{
				if (*ExistingTeam != TeamIndex)
				{
					OutError = FString::Printf(TEXT("party %s is split across teams"), *Player.PartyId);
					return false;
				}
			}
			else
			{
				PartyTeams.Add(Player.PartyId, TeamIndex);
			}
		}
	}

	if (PlayerIds.Num() != Rules.PlayerCount)
	{
		OutError = FString::Printf(TEXT("expected %d unique players, received %d"), Rules.PlayerCount, PlayerIds.Num());
		return false;
	}
	for (const TPair<FString, TArray<FNFQueuedPlayer>>& Party : Parties)
	{
		if (Party.Value.Num() > Rules.MaxPartySize)
		{
			OutError = FString::Printf(TEXT("party %s exceeds the %d-player limit"), *Party.Key, Rules.MaxPartySize);
			return false;
		}
		const FString& LeaderId = Party.Value[0].PartyLeaderId;
		bool bLeaderIsMember = false;
		for (const FNFQueuedPlayer& Player : Party.Value)
		{
			if (Player.PartyLeaderId != LeaderId)
			{
				OutError = FString::Printf(TEXT("party %s has inconsistent leader IDs"), *Party.Key);
				return false;
			}
			bLeaderIsMember |= Player.PlayerId == LeaderId;
		}
		if (!bLeaderIsMember)
		{
			OutError = FString::Printf(TEXT("party %s leader is not in the roster"), *Party.Key);
			return false;
		}
	}
	return true;
}

FString UNF_DedicatedMatchSubsystem::MakeAssignmentSignature(const TArray<FNFMatchTeamAssignment>& Teams) const
{
	TArray<FString> SerializedTeams;
	for (const FNFMatchTeamAssignment& Team : Teams)
	{
		TArray<FString> Members;
		for (const FNFQueuedPlayer& Player : Team.Players)
		{
			Members.Add(FString::Printf(TEXT("%s,%s,%s"), *Player.PlayerId, *Player.PartyId, *Player.PartyLeaderId));
		}
		Members.Sort();
		SerializedTeams.Add(FString::Join(Members, TEXT(";")));
	}
	return FString::Join(SerializedTeams, TEXT("|"));
}

void UNF_DedicatedMatchSubsystem::TryApplyTeamAssignments()
{
	if (bTeamAssignmentsApplied)
	{
		return;
	}

	// 인원 검사보다 먼저 서버 GameMode의 규칙을 읽어야 1v1·2v2에서도 팀 배정이 시작된다.
	UWorld* World = GetWorld();
	const ANF_GameMode* GameMode = World ? World->GetAuthGameMode<ANF_GameMode>() : nullptr;
	ANF_GameState* GameState = World ? World->GetGameState<ANF_GameState>() : nullptr;
	if (!World || World->GetNetMode() == NM_Client || !GameMode || !GameState)
	{
		return;
	}
	const int32 ExpectedPlayerCount = GameMode->GetMatchDefinition().PlayerCount;
	if (SubmittedPlayerIds.Num() != ExpectedPlayerCount || GameState->PlayerArray.Num() != ExpectedPlayerCount)
	{
		return;
	}

	TSet<ANF_PlayerState*> ConnectedStates;
	for (APlayerState* BaseState : GameState->PlayerArray)
	{
		ANF_PlayerState* PlayerState = Cast<ANF_PlayerState>(BaseState);
		if (!IsValid(PlayerState))
		{
			UE_LOG(LogProject_NF, Error, TEXT("Cannot apply teams: a connection does not use ANF_PlayerState."));
			return;
		}
		ConnectedStates.Add(PlayerState);
		// Do not wait for Pawns/GAS here: ANF_GameMode::RestartPlayer only spawns Pawns after a TeamId is
		// assigned, so requiring a Pawn first deadlocked the match in Waiting. The GameMode spawns the
		// initial Pawns in HandleServerTeamIdsAssigned and waits for GAS in TryCompleteInitialTeamSpawns.
	}
	if (ConnectedStates.Num() != ExpectedPlayerCount)
	{
		return;
	}

	for (const FNFMatchTeamAssignment& Team : CurrentTeams)
	{
		for (const FNFQueuedPlayer& Player : Team.Players)
		{
			const TWeakObjectPtr<ANF_PlayerState>* State = SubmittedPlayerStates.Find(Player.PlayerId);
			if (!State || !State->IsValid() || !ConnectedStates.Contains(State->Get()))
			{
				UE_LOG(LogProject_NF, Error, TEXT("Lobby player %s is not connected to this server."), *Player.PlayerId);
				return;
			}
		}
	}

	TArray<FNFServerTeamIdAssignment> AppliedTeamIds;
	AppliedTeamIds.Reserve(ExpectedPlayerCount);
	for (int32 TeamIndex = 0; TeamIndex < CurrentTeams.Num(); ++TeamIndex)
	{
		for (const FNFQueuedPlayer& Player : CurrentTeams[TeamIndex].Players)
		{
			const TWeakObjectPtr<ANF_PlayerState>* State = SubmittedPlayerStates.Find(Player.PlayerId);
			if (!State || !State->IsValid() || !State->Get()->SetNFTeamID(TeamIndex + 1))
			{
				UE_LOG(LogProject_NF, Error, TEXT("Failed to set team %d for %s."), TeamIndex + 1, *Player.PlayerId);
				return;
			}
			FNFServerTeamIdAssignment& Assignment = AppliedTeamIds.AddDefaulted_GetRef();
			Assignment.PlayerState = State->Get();
			Assignment.TeamId = TeamIndex + 1;
		}
	}

	bTeamAssignmentsApplied = true;
	OnServerTeamIdsAssigned.Broadcast(AppliedTeamIds);
	UE_LOG(LogProject_NF, Display, TEXT("Applied lobby teams to all %d players."), ExpectedPlayerCount);
}

void UNF_DedicatedMatchSubsystem::HandleMatchCompleted(const FNF_MatchResult& Result)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client || bMatchCompletedHandled || bMatchAbortHandled ||
		Result.Outcome != ENF_MatchOutcome::Victory || Result.EndReason != ENF_MatchEndReason::EscapeSucceeded ||
		Result.WinningTeamId <= 0) return;

	bMatchCompletedHandled = true;
	CompletedResult = Result;
	SubmittedPlayerStates.Reset();
	SubmittedPlayerIds.Reset();
	CurrentTeams.Reset();
	ExpectedAssignmentSignature.Reset();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (ANF_PlayerController* PC = Cast<ANF_PlayerController>(It->Get()))
		{
			PC->ClientHandleMatchCompleted(CompletedResult);
		}
		else if (ANF_MatchLobbyPlayerController* LobbyPC = Cast<ANF_MatchLobbyPlayerController>(It->Get()))
		{
			LobbyPC->ClientHandleMatchCompleted(CompletedResult);
		}
		else
		{
			UE_LOG(LogProject_NF, Error, TEXT("Match completion requires an NF player controller: %s"), *GetNameSafe(It->Get()));
		}
	}
	BeginSessionCleanup();
}

void UNF_DedicatedMatchSubsystem::HandleMatchAbort(const FNF_MatchResult& Result)
{
	if (bMatchAbortHandled || bMatchCompletedHandled)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client ||
		Result.Outcome != ENF_MatchOutcome::Aborted ||
		Result.EndReason == ENF_MatchEndReason::None ||
		Result.EndReason == ENF_MatchEndReason::EscapeSucceeded ||
		Result.WinningTeamId != INDEX_NONE)
	{
		return;
	}
	bMatchAbortHandled = true;
	CompletedResult = Result;
	SubmittedPlayerStates.Reset();
	SubmittedPlayerIds.Reset();
	CurrentTeams.Reset();
	ExpectedAssignmentSignature.Reset();

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (ANF_PlayerController* PC = Cast<ANF_PlayerController>(It->Get()))
		{
			PC->ClientHandleMatchCompleted(CompletedResult);
		}
		else if (ANF_MatchLobbyPlayerController* LobbyPC = Cast<ANF_MatchLobbyPlayerController>(It->Get()))
		{
			LobbyPC->ClientHandleMatchCompleted(CompletedResult);
		}
		else
		{
			UE_LOG(LogProject_NF, Error, TEXT("Match abort requires an NF player controller: %s"), *GetNameSafe(It->Get()));
		}
	}

	BeginSessionCleanup();
}

void UNF_DedicatedMatchSubsystem::BeginSessionCleanup()
{
	UWorld* World = GetWorld();
	if (!World) return;
	// Bound the wait even if the OSS accepts the request but never calls back.
	World->GetTimerManager().SetTimer(SessionCleanupTimerHandle, this,
		&ThisClass::HandleSessionCleanupTimeout, 10.0f, false);
	IOnlineSessionPtr SessionInterface;
	if (IOnlineSubsystem* OSS = Online::GetSubsystem(World))
	{
		SessionInterface = OSS->GetSessionInterface();
	}
	if (SessionInterface.IsValid() && SessionInterface->GetNamedSession(DedicatedMatchSessionName))
	{
		DestroySessionCompleteHandle = SessionInterface->AddOnDestroySessionCompleteDelegate_Handle(
			FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::HandleSessionDestroyed));
		if (SessionInterface->DestroySession(DedicatedMatchSessionName))
		{
			return;
		}
		SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
		DestroySessionCompleteHandle.Reset();
	}
	ScheduleDedicatedServerExit();
}

void UNF_DedicatedMatchSubsystem::HandleSessionDestroyed(FName SessionName, bool bWasSuccessful)
{
	if (SessionName != DedicatedMatchSessionName) return;
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(SessionCleanupTimerHandle);
	if (IOnlineSubsystem* OSS = Online::GetSubsystem(GetWorld()))
	{
		if (IOnlineSessionPtr SessionInterface = OSS->GetSessionInterface(); SessionInterface.IsValid()
			&& DestroySessionCompleteHandle.IsValid())
		{
			SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
		}
	}
	DestroySessionCompleteHandle.Reset();
	if (!bWasSuccessful)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("Dedicated match session destruction failed: %s"), *SessionName.ToString());
	}
	ScheduleDedicatedServerExit();
}

void UNF_DedicatedMatchSubsystem::ScheduleDedicatedServerExit()
{
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(SessionCleanupTimerHandle);
	if (!IsRunningDedicatedServer())
	{
		UE_LOG(LogProject_NF, Display, TEXT("Match conclusion handled; editor/listen server remains running."));
		return;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(DedicatedServerExitTimerHandle, this,
			&ThisClass::ExitDedicatedServer, ServerExitDelaySeconds, false);
	}
}

void UNF_DedicatedMatchSubsystem::ExitDedicatedServer()
{
	if (IsRunningDedicatedServer())
	{
		FPlatformMisc::RequestExit(false);
	}
}

void UNF_DedicatedMatchSubsystem::HandleSessionCleanupTimeout()
{
	UE_LOG(LogProject_NF, Warning, TEXT("Dedicated session cleanup timed out; applying one-match-per-process exit policy."));
	HandleSessionDestroyed(DedicatedMatchSessionName, false);
}
