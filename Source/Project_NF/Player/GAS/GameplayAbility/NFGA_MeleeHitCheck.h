#pragma once

#include "CoreMinimal.h"
#include "Common/GAS/GameplayAbility/NFGA_MultiPurposeBase.h"
#include "GamePlay/Weapons/Data/NF_WeaponTypes.h"
#include "NFGA_MeleeHitCheck.generated.h"


enum class ENF_WeaponType : uint8;

UCLASS()
class PROJECT_NF_API UNFGA_MeleeHitCheck : public UNFGA_MultiPurposeBase
{
	GENERATED_BODY()

public:
	UNFGA_MeleeHitCheck();


protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
							 const FGameplayAbilityActivationInfo ActivationInfo,
							 const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
							const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility,
							bool bWasCancelled) override;
	
	
	UFUNCTION(BlueprintCallable)
	void HitCheck(TSubclassOf<UGameplayEffect> GameplayEffectClass, float PayloadMagnitude);

	
private:
	UFUNCTION()
	void OnHitCheckValidData(const FGameplayAbilityTargetDataHandle& Data);
	
	UFUNCTION()
	void OnEndHitCheck(FGameplayEventData EventData);
	
	float GetDamageMagnitude();

	TSubclassOf<UGameplayEffect> GameplayEffectClass_CallBack;

	float PayloadMagnitude_CallBack;
	
};
