#include "Core/Match/NF_MatchGameSession.h"

#include "Project_NF.h"
#include "Core/NF_GameState.h"
#include "Core/Match/NF_MatchRules.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"

const TCHAR* ANF_MatchGameSession::BusyErrorCode = TEXT("NF_SERVER_BUSY");
const TCHAR* ANF_MatchGameSession::MatchTokenOption = TEXT("NFMatch");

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
	if (ConnectedPlayers >= NF_MatchRules::PlayerCount)
	{
		return FString::Printf(TEXT("%s: server full"), BusyErrorCode);
	}

	if (LockedMatchToken.IsEmpty())
	{
		// 토큰 없는 접속(로컬 플레이테스트 등)은 잠그지 않고 기존처럼 받는다.
		if (!Token.IsEmpty())
		{
			LockedMatchToken = Token;
			LockedTime = FPlatformTime::Seconds();
			UE_LOG(LogProject_NF, Display, TEXT("[MatchSession] Server locked to match %s."), *Token);
		}
		return FString();
	}

	if (Token != LockedMatchToken)
	{
		UE_LOG(LogProject_NF, Display, TEXT("[MatchSession] Rejected match %s; server is locked to %s."),
			*Token, *LockedMatchToken);
		return FString::Printf(TEXT("%s: reserved by another match"), BusyErrorCode);
	}
	return FString();
}
