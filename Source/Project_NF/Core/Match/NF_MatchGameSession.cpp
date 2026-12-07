#include "Core/Match/NF_MatchGameSession.h"

#include "Project_NF.h"
#include "Core/Gamemodes/NF_GameMode.h"
#include "Core/Gamemodes/NF_GameState.h"
#include "Core/Match/NF_MatchRules.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "TimerManager.h"

THIRD_PARTY_INCLUDES_START
#include "steam/steam_gameserver.h"
THIRD_PARTY_INCLUDES_END

const TCHAR* ANF_MatchGameSession::BusyErrorCode = TEXT("NF_SERVER_BUSY");
const char* ANF_MatchGameSession::SteamServerGameDir = "projectnf";
const TCHAR* ANF_MatchGameSession::MatchTokenOption = TEXT("NFMatch");
const TCHAR* ANF_MatchGameSession::MatchQueueOption = TEXT("NFQueue");

namespace
{
	// 잠근 그룹이 아무도 남지 않은 채 이 시간이 지나면 잠금을 풀어 다른 그룹을 받는다.
	constexpr double AbandonedLockSeconds = 30.0;
	// Steam 목록으로만 서버를 찾으면 busy 서버에는 새 접속이 오지 않으므로, 버려진 잠금은 주기적으로 확인해 푼다.
	constexpr float AbandonedLockCheckSeconds = 5.0f;
}

FString ANF_MatchGameSession::MakeSteamServerTag(const FName QueueId, const int32 RulesVersion, const bool bBusy)
{
	return FString::Printf(TEXT("nf-%s-r%d-%s"), *QueueId.ToString().ToLower(), RulesVersion, bBusy ? TEXT("busy") : TEXT("idle"));
}

void ANF_MatchGameSession::RegisterServer()
{
	Super::RegisterServer();

	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() != NM_DedicatedServer) return;

	World->GetTimerManager().SetTimer(AbandonedLockTimer, this, &ThisClass::TickAbandonedLock, AbandonedLockCheckSeconds, true);

	bool bAdvertise = true;
	GConfig->GetBool(TEXT("NF.Matchmaking"), TEXT("bAdvertiseSteamServer"), bAdvertise, GGameIni);
	// UE 5.7 Steam OSS의 서버 세션 생성(CreateSession, bIsDedicated)은 게임 서버 로그인 완료 플래그를 켜는 코드가 없어
	// 항상 시간 초과로 실패한다. 그래서 SteamShared가 초기화해 둔 Steam 게임 서버 API를 직접 쓴다.
	ISteamGameServer* GameServer = SteamGameServer();
	const ANF_GameMode* GameMode = World->GetAuthGameMode<ANF_GameMode>();
	if (!bAdvertise || !GameServer || !GameMode)
	{
		UE_LOG(LogProject_NF, Display, TEXT("[MatchSession] Steam server list registration skipped (enabled=%d, steam game server=%d)."),
			bAdvertise, GameServer != nullptr);
		return;
	}

	const FNFMatchQueueDefinition& Rules = GameMode->GetMatchDefinition();
	PublishedSteamTag = MakeSteamServerTag(Rules.QueueId, Rules.RulesVersion, !LockedMatchToken.IsEmpty());
	GameServer->SetModDir(SteamServerGameDir);
	GameServer->SetProduct(SteamServerGameDir);
	GameServer->SetGameDescription("Project NF");
	GameServer->SetDedicatedServer(true);
	GameServer->SetMaxPlayerCount(Rules.PlayerCount);
	GameServer->SetPasswordProtected(false);
	GameServer->SetServerName(TCHAR_TO_UTF8(*FString::Printf(TEXT("Project NF %s"), *Rules.QueueId.ToString())));
	GameServer->SetMapName(TCHAR_TO_UTF8(*PublishedSteamTag));
	if (!GameServer->BLoggedOn())
	{
		GameServer->LogOnAnonymous();
	}
	GameServer->SetAdvertiseServerActive(true);
	bSteamServerRegistered = true;
	UE_LOG(LogProject_NF, Display, TEXT("[MatchSession] Advertising on Steam server list as %s."), *PublishedSteamTag);
}

void ANF_MatchGameSession::UpdateSteamServerTag()
{
	UWorld* World = GetWorld();
	const ANF_GameMode* GameMode = World ? World->GetAuthGameMode<ANF_GameMode>() : nullptr;
	ISteamGameServer* GameServer = SteamGameServer();
	if (!bSteamServerRegistered || !GameMode || !GameServer) return;

	const FNFMatchQueueDefinition& Rules = GameMode->GetMatchDefinition();
	const FString NewTag = MakeSteamServerTag(Rules.QueueId, Rules.RulesVersion, !LockedMatchToken.IsEmpty());
	if (NewTag == PublishedSteamTag) return;

	GameServer->SetMapName(TCHAR_TO_UTF8(*NewTag));
	UE_LOG(LogProject_NF, Display, TEXT("[MatchSession] Steam server tag %s -> %s."), *PublishedSteamTag, *NewTag);
	PublishedSteamTag = NewTag;
}

void ANF_MatchGameSession::LogSteamServerLogon()
{
	ISteamGameServer* GameServer = SteamGameServer();
	if (!bSteamServerRegistered || bSteamLogonReported || !GameServer || !GameServer->BLoggedOn()) return;
	bSteamLogonReported = true;
	const SteamIPAddress_t PublicIp = GameServer->GetPublicIP();
	const uint32 Ip = PublicIp.m_unIPv4;
	UE_LOG(LogProject_NF, Display, TEXT("[MatchSession] Logged on to Steam as game server %llu, public IP %u.%u.%u.%u (tag %s)."),
		GameServer->GetSteamID().ConvertToUint64(), (Ip >> 24) & 0xFF, (Ip >> 16) & 0xFF, (Ip >> 8) & 0xFF, Ip & 0xFF, *PublishedSteamTag);
}
bool ANF_MatchGameSession::ReleaseAbandonedLock()
{
	const UWorld* World = GetWorld();
	const ANF_GameState* GameState = World ? World->GetGameState<ANF_GameState>() : nullptr;
	const int32 ConnectedPlayers = GameState ? GameState->PlayerArray.Num() : 0;
	if (LockedMatchToken.IsEmpty() || ConnectedPlayers != 0
		|| FPlatformTime::Seconds() - LockedTime <= AbandonedLockSeconds
		|| !GameState || GameState->GetMatchPhase() != ENF_MatchPhase::Waiting)
	{
		return false;
	}
	UE_LOG(LogProject_NF, Warning, TEXT("[MatchSession] Released abandoned lock %s."), *LockedMatchToken);
	LockedMatchToken.Reset();
	UpdateSteamServerTag();
	return true;
}

void ANF_MatchGameSession::TickAbandonedLock()
{
	LogSteamServerLogon();
	ReleaseAbandonedLock();
}

void ANF_MatchGameSession::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AbandonedLockTimer);
	}
	// Steam 로그오프는 프로세스 종료 시 SteamShared가 처리한다(목록에서 바로 빠진다).
	Super::EndPlay(EndPlayReason);
}

FString ANF_MatchGameSession::ApproveLogin(const FString& Options)
{
	FString Error = Super::ApproveLogin(Options);
	UWorld* World = GetWorld();
	if (!Error.IsEmpty() || !World || World->GetNetMode() != NM_DedicatedServer)
	{
		return Error;
	}

	const ANF_GameState* GameState = World->GetGameState<ANF_GameState>();
	const int32 ConnectedPlayers = GameState ? GameState->PlayerArray.Num() : 0;
	const FString Token = UGameplayStatics::ParseOption(Options, MatchTokenOption);

	// 잠근 그룹이 모두 떠난 채 대기 중이면 서버가 영영 잠기지 않도록 풀어 준다.
	ReleaseAbandonedLock();

	if (!GameState || GameState->GetMatchPhase() != ENF_MatchPhase::Waiting)
	{
		return FString::Printf(TEXT("%s: match in progress"), BusyErrorCode);
	}
	// 모드는 서버를 띄울 때 정한 GameMode(?game=BP_NF_GameMode2v2_C 등)로 고정된다.
	// 다른 모드의 그룹은 같은 큐의 다음 서버로 넘어가도록 거절한다. 큐 ID 없는 접속(로컬 플레이테스트 등)은 검사하지 않는다.
	const ANF_GameMode* GameMode = World->GetAuthGameMode<ANF_GameMode>();
	const FNFMatchQueueDefinition Rules = GameMode ? GameMode->GetMatchDefinition() : FNFMatchQueueDefinition();
	const FString QueueId = UGameplayStatics::ParseOption(Options, MatchQueueOption);
	if (!QueueId.IsEmpty() && FName(*QueueId) != Rules.QueueId)
	{
		UE_LOG(LogProject_NF, Display, TEXT("[MatchSession] Rejected queue %s; this server runs %s."),
			*QueueId, *Rules.QueueId.ToString());
		return FString::Printf(TEXT("%s: queue mismatch"), BusyErrorCode);
	}
	if (ConnectedPlayers >= Rules.PlayerCount)
	{
		return FString::Printf(TEXT("%s: server full"), BusyErrorCode);
	}

	if (!LockedMatchToken.IsEmpty() && Token != LockedMatchToken)
	{
		UE_LOG(LogProject_NF, Display, TEXT("[MatchSession] Rejected match %s; server is locked to %s."),
			*Token, *LockedMatchToken);
		return FString::Printf(TEXT("%s: reserved by another match"), BusyErrorCode);
	}

	// 토큰 없는 접속(로컬 플레이테스트 등)은 잠그지 않고 기존처럼 받는다.
	if (LockedMatchToken.IsEmpty() && !Token.IsEmpty())
	{
		LockedMatchToken = Token;
		LockedTime = FPlatformTime::Seconds();
		UE_LOG(LogProject_NF, Display, TEXT("[MatchSession] Server locked to match %s (queue %s)."),
			*Token, *Rules.QueueId.ToString());
		UpdateSteamServerTag();
	}
	return FString();
}
