#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "TimerManager.h"
#include "NFGA_MonsterLightningRoar.generated.h"

class ANF_MonsterLightningStrike;
class UAnimMontage;

// @Owner: 경환 | 2026-11-18
UCLASS()
class PROJECT_NF_API UNFGA_MonsterLightningRoar : public UGameplayAbility
{
	GENERATED_BODY()
public:
	UNFGA_MonsterLightningRoar();
	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
		const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
protected:
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Lightning")
	TObjectPtr<UAnimMontage> RoarMontage;
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Lightning")
	TSubclassOf<ANF_MonsterLightningStrike> StrikeClass;
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Lightning")
	TSubclassOf<UGameplayEffect> DamageEffect;
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Lightning", meta = (ClampMin = "0.0", Units = "s"))
	float RoarLeadTime = 0.8f;
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Lightning", meta = (ClampMin = "0.05", Units = "s"))
	float WarningDuration = 0.7f;
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Lightning", meta = (ClampMin = "1", ClampMax = "32"))
	int32 StrikeCount = 6;
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Lightning", meta = (ClampMin = "0.0", Units = "cm"))
	float MinStrikeDistance = 200.0f;
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Lightning", meta = (ClampMin = "1.0", Units = "cm"))
	float MaxStrikeDistance = 800.0f;
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Lightning", meta = (ClampMin = "1.0", Units = "cm"))
	float StrikeDamageRadius = 180.0f;
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Lightning", meta = (ClampMin = "0.0"))
	float DamageMultiplier = 1.5f;
private:
	void SpawnStrikes();
	void FinishStrikeWindow();
	UFUNCTION()
	void HandleMontageCompleted();
	UFUNCTION()
	void HandleMontageCancelled();
	bool bMontageCompleted = false;
	bool bStrikeWindowCompleted = false;
	FTimerHandle StrikeSpawnTimer;
	FTimerHandle StrikeWindowTimer;
	TArray<TWeakObjectPtr<ANF_MonsterLightningStrike>> SpawnedStrikes;
};
