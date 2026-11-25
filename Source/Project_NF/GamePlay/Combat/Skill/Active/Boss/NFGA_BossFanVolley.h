#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossPatternBase.h"
#include "NativeGameplayTags.h"
#include "NFGA_BossFanVolley.generated.h"

class ANF_BossLinearProjectile;
class UAnimMontage;
class UGameplayEffect;
class UNiagaraSystem;

namespace NFTag_BossFanVolley
{
	/** Sent by UAN_NF_BossGameplayEvent in the volley montage at the firing frame. */
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Fire);
}

/**
 * Fan volley (HandWalker pattern 3, Attack4).
 *   1) volley at the boss's original facing: play VolleyMontage; at FireTime (or the FireEventTag AnimNotify event)
 *      ProjectileCount projectiles fly out in a fan centred on the mesh front, AngleStep degrees apart
 *      (6 x 15 deg = -37.5 .. +37.5; 7 x 15 deg = -45 .. +45)
 *   2) RotatedVolleyCount more times: turn to original yaw + a random angle from RotationAngles that was not used yet
 *      in this activation, then volley again
 *   3) turn back to the original rotation and end. Cancel / boss death also restores the original yaw instantly.
 * Damage key: Boss.Damage.FanVolley.Projectile (boss combat data row), Damage is the fallback.
 */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BossFanVolley : public UNFGA_BossPatternBase
{
	GENERATED_BODY()

public:
	UNFGA_BossFanVolley();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Server event when a volley's montage starts. Parent implementation plays VolleyMontage on relevant clients. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Fan Volley|Presentation")
	void PlayVolleyMontage(int32 VolleyIndex);
	virtual void PlayVolleyMontage_Implementation(int32 VolleyIndex);

	/** Server event after a volley's projectiles were spawned. YawOffset = rotation from the original facing. */
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Boss|Fan Volley|Presentation")
	void OnVolleyFired(int32 VolleyIndex, float YawOffset, FVector Origin);

	// ---- Animation / timing
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Animation")
	TObjectPtr<UAnimMontage> VolleyMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Animation", meta = (ClampMin = "0.01"))
	float VolleyMontagePlayRate = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Animation")
	FName VolleyMontageStartSection;

	/** GameplayEvent from the montage AnimNotify that fires the volley (first of event / FireTime wins). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Animation", meta = (Categories = "Event.Boss"))
	FGameplayTag FireEventTag;

	/** Animation seconds (at play rate 1) from montage start to the shot. Timer fallback (dedicated servers never
	 *  play boss montages); keep it equal to the AnimNotify time. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Animation", meta = (ClampMin = "0.0", Units = "s"))
	float FireTime = 1.5f;

	/** Used only when VolleyMontage is empty. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Animation", meta = (ClampMin = "0.0", Units = "s"))
	float FallbackMontageLength = 2.5f;

	/** Pause after a volley's montage ends before turning to the next direction. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Animation", meta = (ClampMin = "0.0", Units = "s"))
	float VolleyInterval = 0.2f;

	// ---- Rotation
	/** Yaw offsets from the original facing to choose from (each used at most once per activation). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Rotation")
	TArray<float> RotationAngles = { 60.0f, 120.0f, 180.0f, 240.0f, 300.0f };

	/** Volleys after the first one, each in a new random direction. Clamped to RotationAngles.Num(). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Rotation", meta = (ClampMin = "0"))
	int32 RotatedVolleyCount = 5;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Rotation", meta = (ClampMin = "0.0", Units = "s"))
	float TurnDuration = 0.5f;

	/** Turn back to the original rotation at the end of the pattern. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Rotation", meta = (ClampMin = "0.0", Units = "s"))
	float ReturnTurnDuration = 0.5f;

	/** The mesh's front in mesh (component) space. The HandWalker faces +Y. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Rotation")
	FVector MeshForwardAxis = FVector(0.0f, 1.0f, 0.0f);

	// ---- Projectiles
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "1", ClampMax = "32"))
	int32 ProjectileCount = 6;

	/** Degrees between neighbouring projectiles; the fan is centred on the mesh front. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "0.0", Units = "deg"))
	float AngleStep = 15.0f;

	/** Fan origin in mesh space, projected to the ground (+ProjectileHeight). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile")
	FVector MuzzleMeshOffset = FVector(0.0f, 250.0f, 0.0f);

	/** Spawn distance from the fan origin along each direction. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "0.0", Units = "cm"))
	float ProjectileSpawnRadius = 100.0f;

	/** Height above the ground; keep it inside player capsule height so they cannot walk under. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "0.0", Units = "cm"))
	float ProjectileHeight = 60.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "1.0", Units = "cm/s"))
	float ProjectileSpeed = 1400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "1.0", Units = "cm"))
	float ProjectileMaxDistance = 3000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "1.0", Units = "cm"))
	float ProjectileHitRadius = 60.0f;

	/** Fallback when the boss combat data row has no Boss.Damage.FanVolley.Projectile entry. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "0.0"))
	float Damage = 25.0f;

	/** Visual/behaviour BP of ANF_BossLinearProjectile (mesh, hit Niagara, pierce). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile")
	TSubclassOf<ANF_BossLinearProjectile> ProjectileClass;

	// ---- Fire VFX (slam impact, played on every volley when the projectiles leave)
	/** One-shot (non-looping) Niagara played at the slam point on each volley. Empty = no effect. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|VFX")
	TObjectPtr<UNiagaraSystem> FireNiagara;

	/** Effect location in mesh space, projected to the ground. Defaults to the fan origin (MuzzleMeshOffset). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|VFX")
	FVector FireNiagaraMeshOffset = FVector(0.0f, 250.0f, 0.0f);

	/** Extra height above the ground. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|VFX", meta = (Units = "cm"))
	float FireNiagaraHeight = 0.0f;

	/** Rotate the effect to the current fan direction (otherwise world-aligned). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|VFX")
	bool bAlignFireNiagaraToFan = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|VFX")
	FVector FireNiagaraScale = FVector::OneVector;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|VFX", meta = (ClampMin = "0.01"))
	float FireNiagaraPlayRate = 1.0f;

	// ---- Damage
	/** Optional override. Empty uses CommonDamageEffectClass from DA_NF_DamageGE (GE Manager). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	FGameplayTag DamageMagnitudeTag;

	/** Executed on every client once per volley when the projectiles fly out (the slam), at the projectile origin.
	 * GC_Boss_FanVolley_Fire plays the sound by overriding Play Cue Sound. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag FireCueTag;

private:
	enum class ETurnPurpose : uint8 { NextVolley, ReturnToOriginal };

	void StartVolley();
	void Fire();
	void AfterVolley();
	void StartTurn(float TargetYaw, float Duration, ETurnPurpose Purpose);
	void UpdateTurn();
	void FinishTurn();
	void RestoreOriginalYaw();
	bool CheckBossAlive();

	UFUNCTION()
	void HandleFireEvent(FGameplayEventData Payload);

	FVector GetMeshForward2D() const;
	FVector ProjectToGround(const FVector& Location) const;
	float ToGameTime(float AnimTime) const;

	float OriginalYaw = 0.0f;
	float CurrentYawOffset = 0.0f;
	bool bHasOriginalYaw = false;
	bool bWaitingForFire = false;
	int32 CurrentVolleyIndex = 0;
	TArray<float> RemainingAngles;
	double MontageStartTime = 0.0;

	float TurnFromYaw = 0.0f;
	float TurnDeltaYaw = 0.0f;
	float TurnTime = 0.0f;
	double TurnStartTime = 0.0;
	ETurnPurpose TurnPurpose = ETurnPurpose::NextVolley;

	TArray<TWeakObjectPtr<ANF_BossLinearProjectile>> Projectiles;
	FTimerHandle PhaseTimer;
	FTimerHandle TurnTimer;
};
