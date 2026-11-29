#pragma once

#include "CoreMinimal.h"
#include "NF_MatchPlayerResult.generated.h"

USTRUCT(BlueprintType)
struct FNF_MatchPlayerResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	int32 PlayerId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	FString PlayerName;

	UPROPERTY(BlueprintReadOnly)
	int32 TeamId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	int32 Kills = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 Deaths = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 Assists = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 CombatScore = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 CombatRank = 0;

	// 850.25 피해를 85025로 저장. 정렬과 동점 비교에 같은 단위를 사용
	UPROPERTY(BlueprintReadOnly)
	int64 BossDamageHundredths = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 BossRank = 0;
};