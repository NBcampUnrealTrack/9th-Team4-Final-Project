#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_ConsumableGEDataAsset.generated.h"

class UGameplayEffect;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_ConsumableGEDataAsset : public UDataAsset
{
	GENERATED_BODY()
	
public:
	UNF_ConsumableGEDataAsset();
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Consumable")
	TSubclassOf<UGameplayEffect> HealthPotionEffectClass;
};
