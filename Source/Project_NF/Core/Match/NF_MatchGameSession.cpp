#include "Core/Match/NF_MatchGameSession.h"

#include "Project_NF.h"
#include "Core/NF_GameMode.h"
#include "Core/NF_GameState.h"
#include "Core/Match/NF_MatchRules.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"

const TCHAR* ANF_MatchGameSession::BusyErrorCode = TEXT("NF_SERVER_BUSY");
const TCHAR* ANF_MatchGameSession::MatchTokenOption = TEXT("NFMatch");
const TCHAR* ANF_MatchGameSession::MatchQueueOption = TEXT("NFQueue");

namespace
{
	// 잠근 그룹이 아무도 남지 않은 채 이 시간이 지나면 잠금을 풀어 다른 그룹을 받는다.
	constexpr double AbandonedLockSeconds = 30.0;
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
	if (!LockedMatchToken.IsEmpty() && ConnectedPlayers == 0
		&& FPlatformTime::Seconds() - LockedTime > AbandonedLockSeconds)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[MatchSession] Released abandoned lock %s."), *LockedMatchToken);
		LockedMatchToken.Reset();
	}

	if (!GameState || GameState->GetMatchPhase() != ENF_MatchPhase::Waiting)
	{
		return FString::Printf(TEXT("%s: match in progress"), BusyErrorCode);
	}
	// 다른 그룹이 잡아 둔 서버는 규칙을 건드리기 전에 거절한다. 첫 그룹은 접속 승인 뒤 맵 로딩 동안
	// 아직 플레이어 수에 잡히지 않으므로, 이 잠금이 그 사이 다른 큐가 규칙을 바꾸는 것을 막는다.
	if (!LockedMatchToken.IsEmpty() && Token != LockedMatchToken)
	{
		UE_LOG(LogProject_NF, Display, TEXT("[MatchSession] Rejected match %s; server is locked to %s."),
			*Token, *LockedMatchToken);
		return FString::Printf(TEXT("%s: reserved by another match"), BusyErrorCode);
	}

	// 모드 공용 서버: 비어 있는 서버는 첫 그룹의 큐(8인/2v2/1v1) 규칙으로 전환한다.
	// 큐 ID 없는 접속(로컬 플레이테스트 등)은 서버의 현재 규칙을 그대로 쓴다.
	ANF_GameMode* GameMode = World->GetAuthGameMode<ANF_GameMode>();
	const FString QueueId = UGameplayStatics::ParseOption(Options, MatchQueueOption);
	if (GameMode && !QueueId.IsEmpty())
	{
		FNFMatchQueueDefinition Requested;
		if (!NF_MatchRules::FindQueueDefinition(FName(*QueueId), Requested) || !GameMode->TryApplyMatchDefinition(Requested))
		{
			UE_LOG(LogProject_NF, Display, TEXT("[MatchSession] Rejected queue %s; this server runs %s."),
				*QueueId, *GameMode->GetMatchDefinition().QueueId.ToString());
			return FString::Printf(TEXT("%s: queue mismatch"), BusyErrorCode);
		}
	}

	const int32 PlayerLimit = GameMode ? GameMode->GetMatchDefinition().PlayerCount : NF_MatchRules::PlayerCount;
	if (ConnectedPlayers >= PlayerLimit)
	{
		return FString::Printf(TEXT("%s: server full"), BusyErrorCode);
	}

	// 토큰 없는 접속(로컬 플레이테스트 등)은 잠그지 않고 기존처럼 받는다.
	if (LockedMatchToken.IsEmpty() && !Token.IsEmpty())
	{
		LockedMatchToken = Token;
		LockedTime = FPlatformTime::Seconds();
		UE_LOG(LogProject_NF, Display, TEXT("[MatchSession] Server locked to match %s (queue %s)."),
			*Token, GameMode ? *GameMode->GetMatchDefinition().QueueId.ToString() : TEXT("?"));
	}
	return FString();
}
