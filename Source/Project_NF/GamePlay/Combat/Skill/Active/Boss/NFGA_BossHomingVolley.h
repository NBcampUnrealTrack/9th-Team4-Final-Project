#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossPatternBase.h"
#include "NFGA_BossHomingVolley.generated.h"

class ANF_BossHomingProjectile;
class UAnimMontage;
class UNiagaraSystem;

/** Select up to three nearby players and launch homing missiles from LaunchEffectSocket that track them in 3D. */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BossHomingVolley : public UNFGA_BossPatternBase
{
	GENERATED_BODY()
public:
	UNFGA_BossHomingVolley();
	static constexpr float ShotInterval = 0.6f;
	static constexpr float RoundInterval = 5.f;
	static constexpr int32 RoundCount = 3;
protected:
	/** Runs once on the server for each successful shot. Use Spawn Replicated Boss Niagara in this event. */
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Boss|Homing|VFX")
	void OnHomingMissileLaunched(ANF_BossBase* Boss, ANF_BossHomingProjectile* Projectile, FTransform BossEffectTransform);
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing|VFX")
	TObjectPtr<UNiagaraSystem> LaunchNiagaraSystem;
	/** Missile spawn point and launch Niagara location. None or a missing socket falls back to the mesh transform. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing|VFX")
	FName LaunchEffectSocket = NAME_None;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing|VFX")
	FVector LaunchEffectLocalOffset = FVector::ZeroVector;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing|VFX")
	FVector LaunchNiagaraScale = FVector::OneVector;
	/** Executed on every client each time a missile is spawned, at the launch point (socket + offset).
	 * GC_Boss_HomingVolley_Launch plays the sound by overriding Play Cue Sound. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag LaunchCueTag;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing", meta = (ClampMin = "1"))
	float TargetRange = 2500.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing", meta = (ClampMin = "1", ClampMax = "3"))
	int32 MaxTargets = 3;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing", meta = (ClampMin = "1"))
	float ProjectileSpeed = 600.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing", meta = (ClampMin = "1"))
	float DetectionRadius = 120.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing", meta = (ClampMin = "1"))
	float ExplosionRadius = 300.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing", meta = (ClampMin = "0"))
	float AirborneLaunchVelocity = 650.f;
	/** Fallback when the boss combat data row has no Boss.Damage.HomingVolley entry. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing", meta = (ClampMin = "0"))
	float Damage = 40.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing")
	TSubclassOf<ANF_BossHomingProjectile> ProjectileClass;
	/** Replayed for each successfully launched missile, independently of the GA's commit montage. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing|Animation")
	TObjectPtr<UAnimMontage> ShotMontage;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing|Animation", meta = (ClampMin = "0.01"))
	float ShotMontagePlayRate = 1.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing|Animation")
	FName ShotMontageStartSection = NAME_None;
	/** Animation seconds (at play rate 1) from ShotMontage start to the missile + launch Niagara.
	 * With a ShotMontage, the next shot waits until the whole montage has played (at least ShotInterval). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Homing|Animation", meta = (ClampMin = "0.0", Units = "s"))
	float LaunchDelay = 0.f;
private:
	void BeginRound();
	void FireNextMissile();
	void LaunchPendingMissile();
	void ScheduleNextShot();
	bool FireMissile(ANF_Player* Target);
	void PlayShotMontage(ANF_BossBase* Boss);
	float GetShotCycleTime() const;
	void FinishRound();
	void CheckProjectilesFinished();
	TArray<TWeakObjectPtr<ANF_Player>> RoundTargets;
	int32 StartedRounds = 0;
	int32 NextTargetIndex = 0;
	double LastShotTime = 0.;
	double ShotStartTime = 0.;
	double LastMontageEndTime = 0.;
	TWeakObjectPtr<ANF_Player> PendingTarget;
	bool bAllRoundsFinished = false;
	TArray<TWeakObjectPtr<ANF_BossHomingProjectile>> Projectiles;
	FTimerHandle SequenceTimer;
	FTimerHandle CompletionTimer;
};
