#pragma once

#include "CoreMinimal.h"
#include "Common/Data/Enum/NF_PlayerPawnState.h"
#include "NF_PlayerRespawnState.generated.h"

class APlayerState;

// HUD가 Pawn 교체와 무관하게 조회하는 서버의 리스폰 상태.
USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_PlayerRespawnState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "NF|Respawn")
	TObjectPtr<APlayerState> PlayerState = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Respawn")
	ENF_PlayerPawnState PawnState = ENF_PlayerPawnState::Unknown;

	// RespawnPending 상태에서만 사용하는 서버 기준 시각.
	UPROPERTY(BlueprintReadOnly, Category = "NF|Respawn")
	double RespawnEndServerTime = 0.0;
};
