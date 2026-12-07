#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "NFGA_MonsterRangedAttack.generated.h"

class ANF_MonsterProjectile;
class USoundBase;

UCLASS()
class PROJECT_NF_API UNFGA_MonsterRangedAttack : public UGameplayAbility
{
	GENERATED_BODY()
	
public:
	UNFGA_MonsterRangedAttack();

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

protected:
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Monster|RangedAttack")
	void OnRangedAttackStarted(AActor* MonsterActor);

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|RangedAttack",
		meta = (ClampMin = "1"))
	int32 BurstShotCount = 1;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|RangedAttack",
		meta = (ClampMin = "0.01", Units = "s"))
	float BurstShotInterval = 0.17f;

	UFUNCTION()
	void HandleAttackDelayFinished();

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|RangedAttack")
	TSubclassOf<ANF_MonsterProjectile> ProjectileClass;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|RangedAttack|Audio")
	TSoftObjectPtr<USoundBase> ProjectileFireSound;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|RangedAttack",
		meta = (ClampMin = "0.0"))
	float AttackInterval = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|RangedAttack",
		meta = (ClampMin = "1.0", Units = "cm"))
	float ProjectileAttackRange = 1200.0f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|RangedAttack",
		meta = (ClampMin = "0.0"))
	float ProjectileSpawnForwardOffset = 100.0f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|RangedAttack")
	FVector ProjectileSpawnOffset = FVector(0.0f, 0.0f, 80.0f);

private:
	bool FireProjectile();
	void QueueNextAttackStep();
	void FinishRangedAttack(bool bWasCancelled);

	UFUNCTION()
	void HandleBurstShotDelayFinished();

	int32 RemainingBurstShots = 0;
};
