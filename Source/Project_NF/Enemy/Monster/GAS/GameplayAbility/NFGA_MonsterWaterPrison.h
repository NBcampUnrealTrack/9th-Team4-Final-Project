#pragma once

#include "Abilities/GameplayAbility.h"
#include "NFGA_MonsterWaterPrison.generated.h"

UCLASS()
class PROJECT_NF_API UNFGA_MonsterWaterPrison : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UNFGA_MonsterWaterPrison();

protected:
	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|WaterPrison",
		meta = (ClampMin = "1.0", Units = "cm"))
	float ExplosionRadius = 450.0f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|WaterPrison",
		meta = (ClampMin = "0.0"))
	float ExplosionDamageMultiplier = 1.5f;
};
