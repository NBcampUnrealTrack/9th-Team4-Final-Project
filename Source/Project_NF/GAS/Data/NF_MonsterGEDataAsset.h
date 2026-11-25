#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_MonsterGEDataAsset.generated.h"

class UGameplayEffect;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_MonsterGEDataAsset : public UDataAsset
{
	GENERATED_BODY()
	
public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Monster")
	TSubclassOf<UGameplayEffect> DefaultAttributesEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Monster")
	TSubclassOf<UGameplayEffect> WheelDroneDefaultAttributesEffectClass;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Monster")
	TSubclassOf<UGameplayEffect> GuardDefaultAttributesEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Monster")
	TSubclassOf<UGameplayEffect> RangeDefaultAttributesEffectClass;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Monster")
	TSubclassOf<UGameplayEffect> BeastDefaultAttributesEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Monster")
	TSubclassOf<UGameplayEffect> LobsterDefaultAttributesEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Monster")
	TSubclassOf<UGameplayEffect> MonsterDamageToPlayerEffectClass;
};
