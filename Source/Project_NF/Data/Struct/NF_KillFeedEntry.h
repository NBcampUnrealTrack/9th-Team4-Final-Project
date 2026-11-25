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

	UPROPERTY(BlueprintReadOnly)
	int32 VictimTeamId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	FString VictimName;
	
	UPROPERTY(BlueprintReadOnly)
	int32 AssistTeamId = INDEX_NONE;
	
	UPROPERTY(BlueprintReadOnly)
	FString AssistName;
};
