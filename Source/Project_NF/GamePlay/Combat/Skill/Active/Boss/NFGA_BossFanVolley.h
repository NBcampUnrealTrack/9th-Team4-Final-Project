#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossPatternBase.h"
#include "NativeGameplayTags.h"
#include "NFGA_BossFanVolley.generated.h"

class ANF_BossLinearProjectile;
class UAnimMontage;
class UGameplayEffect;
class UNiagaraSystem;
class USoundBase;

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
	virtual void GetDamageDataTags(TArray<FGameplayTag>& OutTags) const override;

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

	/** Keep ProjectileHeight over the floor while flying: climbs steps/pit edges up to ProjectileMaxStepHeight and drops
	 *  down ledges, so the fan reaches players on another floor level. Taller walls still stop it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile")
	bool bProjectileFollowGround = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "0.0", Units = "cm", EditCondition = "bProjectileFollowGround"))
	float ProjectileMaxStepHeight = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "1.0", Units = "cm/s"))
	float ProjectileSpeed = 1400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "1.0", Units = "cm"))
	float ProjectileMaxDistance = 3000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "1.0", Units = "cm"))
	float ProjectileHitRadius = 60.0f;

	/** Fallback when the boss combat data row has no Boss.Damage.FanVolley.Projectile entry. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "0.0"))
	float Damage = 25.0f;

	/** Projectiles fly straight until a living player comes within this distance (ahead of them), then turn toward
	 * that player. 0 = never home. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "0.0", Units = "cm"))
	float ProjectileHomingRadius = 300.0f;

	/** Horizontal turn speed while homing, in degrees per second. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile", meta = (ClampMin = "0.0"))
	float ProjectileHomingTurnRate = 360.0f;

	/** Visual/behaviour BP of ANF_BossLinearProjectile (mesh, hit Niagara, pierce). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Projectile")
	TSubclassOf<ANF_BossLinearProjectile> ProjectileClass;

	// ---- Fire VFX (slam impact, played on every volley when the projectiles leave)
	/** Niagara played at the slam point on each volley. Empty = no effect. Looping systems need FireNiagaraDuration. */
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

	/** Game seconds before the effect is stopped (spawning stops, live particles get ~1 s, then it is cut).
	 * Required for looping systems such as NS_MeshLaser. 0 = until the system completes by itself. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|VFX", meta = (ClampMin = "0.0", Units = "s"))
	float FireNiagaraDuration = 0.0f;

	// ---- Body hits (no decal): the hand steps back, then lunges forward into the slam on every volley
	/** Circle hit behind the boss while it steps back (BackHitTime after each volley montage starts). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit")
	bool bApplyBackHit = true;

	/** Animation seconds (at play rate 1) from the volley montage start to the back hit. Attack4 root moves back
	 *  fastest around 0.17 ~ 0.33 s and stops at ~0.67 s. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit", meta = (ClampMin = "0.0", Units = "s"))
	float BackHitTime = 0.33f;

	/** Back hit centre in mesh space (scales with the mesh), projected to the ground. The HandWalker faces +Y. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit")
	FVector BackHitMeshOffset = FVector(0.0f, -450.0f, 0.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit", meta = (ClampMin = "1.0", Units = "cm"))
	float BackHitRadius = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit", meta = (Categories = "Boss.Damage"))
	FGameplayTag BackHitDamageDataTag;

	/** Fallback when the boss combat data row has no BackHitDamageDataTag entry. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit", meta = (ClampMin = "0.0"))
	float BackHitDamage = 30.0f;

	/** Circle hit in front of the boss when it lunges forward and the projectiles/Niagara fire. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit")
	bool bApplyFrontHit = true;

	/** Front hit centre in mesh space (scales with the mesh), projected to the ground. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit")
	FVector FrontHitMeshOffset = FVector(0.0f, 450.0f, 0.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit", meta = (ClampMin = "1.0", Units = "cm"))
	float FrontHitRadius = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit", meta = (Categories = "Boss.Damage"))
	FGameplayTag FrontHitDamageDataTag;

	/** Fallback when the boss combat data row has no FrontHitDamageDataTag entry. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit", meta = (ClampMin = "0.0"))
	float FrontHitDamage = 30.0f;

	/** Move both hit centres with the animation: the anchor bone's current displacement from its reference pose
	 *  (mesh space) is added to Back/FrontHitMeshOffset. Offsets are then relative to where the body actually is
	 *  at the hit frame, so they should no longer bake in the step back / lunge distance. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit")
	bool bBodyHitFollowAnimation = true;

	/** Bone whose animated movement the hit centres follow. None = the skeleton root bone. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit", meta = (EditCondition = "bBodyHitFollowAnimation"))
	FName BodyHitAnchorBone;

	/** Vertical half extent of both hit cylinders around the ground point. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit", meta = (ClampMin = "1.0", Units = "cm"))
	float BodyHitHalfHeight = 700.0f;

	/** Draw the hit cylinders for 1.5 s (red = back, orange = front) to tune offsets/radii. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Fan Volley|Body Hit")
	bool bDrawBodyHitDebug = false;

	// ---- Damage
	/** Optional override. Empty uses CommonDamageEffectClass from DA_NF_DamageGE (GE Manager). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	FGameplayTag DamageMagnitudeTag;

	/** Executed on every client before each volley's slam (WarningSoundTime after the volley montage starts), at the boss.
	 * GC_Boss_FanVolley_Warning. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag WarningCueTag;

	/** One is picked at random on the server per volley; UNFGC_Sound plays it via UNF_AudioSubsystem::PlaySFXAtLocation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound")
	TArray<TObjectPtr<USoundBase>> WarningSounds;

	/** Animation seconds (at play rate 1) from the volley montage start to the warning sound. Keep it before FireTime. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound", meta = (ClampMin = "0.0", Units = "s"))
	float WarningSoundTime = 0.0f;

	/** Executed on every client once per volley when the projectiles fly out (the slam), at the projectile origin.
	 * GC_Boss_FanVolley_Fire plays FireSound via PlaySFXAtLocation. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag FireCueTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound")
	TObjectPtr<USoundBase> FireSound;

private:
	enum class ETurnPurpose : uint8 { NextVolley, ReturnToOriginal };

	void StartVolley();
	void Fire();
	void PlayWarningSound();
	void ApplyBackHit();
	void ApplyBodyHit(const FVector& MeshOffset, float Radius, const FGameplayTag& DataTag, float FallbackDamage,
		const FColor& DebugColor, const TCHAR* Label);
	void AfterVolley();
	void StartTurn(float TargetYaw, float Duration, ETurnPurpose Purpose);
	void UpdateTurn();
	void FinishTurn();
	void RestoreOriginalYaw();
	bool CheckBossAlive();

	UFUNCTION()
	void HandleFireEvent(FGameplayEventData Payload);

	FVector GetMeshForward2D() const;
	/** Mesh-space displacement of BodyHitAnchorBone from its reference pose (zero when disabled or not found). */
	FVector GetAnimatedBodyOffset(const USkeletalMeshComponent* Mesh) const;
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
	FTimerHandle WarningSoundTimer;
	FTimerHandle BackHitTimer;
};
