#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_PlayerGEDataAsset.generated.h"

class UGameplayEffect;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_PlayerGEDataAsset : public UDataAsset
{
	GENERATED_BODY()
	
public:
	UPROPERTY(EditDefaultsOnly, Category = "GameplayEffects|Player")
	TSubclassOf<UGameplayEffect> NF_IncomingDamage_GEClass;
	
	UPROPERTY(EditDefaultsOnly, Category = "GameplayEffects|Player")
	TSubclassOf<UGameplayEffect> NF_IncomingExp_GEClass;
	
	UPROPERTY(EditDefaultsOnly, Category = "GameplayEffects|Player")
	TSubclassOf<UGameplayEffect> NF_ShieldRecovery_GEClass;
	
	UPROPERTY(EditDefaultsOnly, Category = "GameplayEffects|Player")
	TSubclassOf<UGameplayEffect> NF_ShieldRecoveryBlocked_GEClass;
	
	UPROPERTY(EditDefaultsOnly, Category = "GameplayEffects|Player")
	TSubclassOf<UGameplayEffect> NF_DownedHPDecrease_GEClass;

	// 민웅 추가 
	UPROPERTY(EditDefaultsOnly, Category = "GameplayEffects|Team Sign")
	TSubclassOf<UGameplayEffect> NF_CombatReveal_GEClass;
	//민웅 추가 끝
};
