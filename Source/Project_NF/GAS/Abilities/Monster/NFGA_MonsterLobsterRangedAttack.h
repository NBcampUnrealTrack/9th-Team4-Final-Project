#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "NFGA_MonsterLobsterRangedAttack.generated.h"

class ANF_Monster;
class ANF_MonsterProjectile;
class UAnimMontage;

UCLASS()
class PROJECT_NF_API UNFGA_MonsterLobsterRangedAttack : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UNFGA_MonsterLobsterRangedAttack();

	virtual bool CanActivateAbility(
		FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags,
		const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(
		FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|RangedAttack")
	TObjectPtr<UAnimMontage> AttackMontage;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|RangedAttack")
	FName ProjectileSpawnSocketName = TEXT("Lobster1ProjectileSocket");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|RangedAttack")
	TSubclassOf<ANF_MonsterProjectile> ProjectileClass;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|RangedAttack",
		meta = (ClampMin = "0.0"))
	float RangedDamageMultiplier = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|RangedAttack",
		meta = (ClampMin = "1.0", Units = "cm"))
	float MaxAttackRange = 1500.0f;

private:
	AActor* FindAttackTarget(const ANF_Monster& Monster) const;
	FName ResolveProjectileSpawnPoint(const ANF_Monster& Monster) const;

	UFUNCTION()
	void HandleFireEvent(FGameplayEventData Payload);

	UFUNCTION()
	void HandleMontageCompleted();

	UFUNCTION()
	void HandleMontageCancelled();

	TWeakObjectPtr<AActor> AttackTarget;
	bool bHasFired = false;
};
