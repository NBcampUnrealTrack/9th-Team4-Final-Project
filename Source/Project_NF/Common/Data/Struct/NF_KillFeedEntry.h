#pragma once

#include "CoreMinimal.h"
#include "NF_KillFeedEntry.generated.h"

USTRUCT(BlueprintType)
struct FNF_KillFeedEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	int32 KillerTeamId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	FString KillerName;

	// 로컬 플레이어 강조 표시용 PlayerState PlayerId
	UPROPERTY(BlueprintReadOnly)
	int32 KillerPlayerId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	int32 VictimTeamId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	FString VictimName;

	UPROPERTY(BlueprintReadOnly)
	int32 VictimPlayerId = INDEX_NONE;
	
	UPROPERTY(BlueprintReadOnly)
	int32 AssistTeamId = INDEX_NONE;
	
	UPROPERTY(BlueprintReadOnly)
	FString AssistName;
};
