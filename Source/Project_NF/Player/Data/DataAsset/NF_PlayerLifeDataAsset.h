#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_PlayerLifeDataAsset.generated.h"

class UGameplayEffect;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_PlayerLifeDataAsset : public UDataAsset
{
	GENERATED_BODY()
	
public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Life|Revive")
	TSubclassOf<UGameplayEffect> ReviveHealthEffectClass;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Life|Revive", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float ReviveHealthRate = 0.3f;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Life|Revive", meta = (ClampMin = "1.0"))
	float MaxReviveDistance = 100.0f;
};
