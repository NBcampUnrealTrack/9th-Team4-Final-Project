#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "NF_BuffStatusTypes.generated.h"

// 내부 GA/GE 구현과 무관하게 버프창이 읽는 한 항목. 같은 태그는 하나로 합산한다.
USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_BuffStatusEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "NF|Buff Status")
	FGameplayTag EffectTag;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Buff Status")
	bool bActive = false;
	UPROPERTY(BlueprintReadOnly, Category = "NF|Buff Status")
	bool bIsDebuff = false;
	UPROPERTY(BlueprintReadOnly, Category = "NF|Buff Status")
	bool bInfinite = false;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Buff Status")
	int32 StackCount = 0;
	UPROPERTY(BlueprintReadOnly, Category = "NF|Buff Status")
	int32 MaxStackCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Buff Status")
	float Duration = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "NF|Buff Status")
	double EndServerTime = 0.0;

	bool operator==(const FNF_BuffStatusEntry& Other) const
	{
		return EffectTag == Other.EffectTag && bActive == Other.bActive && bIsDebuff == Other.bIsDebuff
			&& bInfinite == Other.bInfinite && StackCount == Other.StackCount && MaxStackCount == Other.MaxStackCount
			&& Duration == Other.Duration && EndServerTime == Other.EndServerTime;
	}
};
