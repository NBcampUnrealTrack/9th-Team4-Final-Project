#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossPatternBase.h"
#include "NativeGameplayTags.h"
#include "NFGA_BossGravityWell.generated.h"

class ANF_BossGravityWell;
class ANF_BossGravityWellProjectile;
class ANF_BossLoopingNiagara;
class ANF_Player;
class UAnimMontage;
class UGameplayEffect;
class UNiagaraSystem;
class UMaterialInterface;
class USoundBase;

namespace NFTag_BossGravityWell
{
	/** Sent by UAN_NF_BossGameplayEvent in the fire montage at the launch frame. */
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Fire);
}

/**
 * Gravity well (HandWalker pattern 2).
 *   1) optional: turn the mesh front (MeshForwardAxis) toward the nearest living player
 *   2) play FireMontage (Attack5). At the launch frame - the FireEventTag GameplayEvent from the montage's
 *      AnimNotify, or FireTime as a timer fallback (dedicated servers never play boss montages) - one projectile
 *      flies from the muzzle to the ground TargetDistance ahead of the boss (warning decal shown at the target)
 *   3) on landing: WellNiagara plays until the explosion and an ANF_BossGravityWell pulls every living player inside
 *      WellRadius toward the centre (server-authoritative, predicted root motion force - see ANF_BossGravityWell)
 *   4) ExplosionDelay (default 6 s) after the launch: the well collapses, ExplosionNiagara plays and players inside ExplosionRadius take damage
 * Damage key: Boss.Damage.GravityWell.Explosion (boss combat data row), Damage is the fallback.
 */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BossGravityWell : public UNFGA_BossPatternBase
{
	GENERATED_BODY()

public:
	UNFGA_BossGravityWell();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Server event when the fire montage starts. Parent implementation plays FireMontage on relevant clients. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Gravity Well|Presentation")
	void PlayFireMontage();
	virtual void PlayFireMontage_Implementation();

	/** Server event when the projectile is launched. */
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Boss|Gravity Well|Presentation")
	void OnProjectileFired(FVector Origin, FVector TargetLocation);

	/** Server event when the well opens at the landing point (pull starts). */
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Boss|Gravity Well|Presentation")
	void OnGravityWellStarted(FVector Center);

	/** Server event when the well explodes, after damage was applied. */
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Boss|Gravity Well|Presentation")
	void OnGravityWellExploded(FVector Center, int32 HitPlayerCount);

	// ---- Facing
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Facing")
	bool bFaceNearestPlayer = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Facing", meta = (ClampMin = "1.0", Units = "cm"))
	float FaceTargetRange = 6000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Facing", meta = (ClampMin = "0.0", Units = "s"))
	float TurnDuration = 0.35f;

	/** The mesh's front in mesh (component) space. The HandWalker faces +Y. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Facing")
	FVector MeshForwardAxis = FVector(0.0f, 1.0f, 0.0f);

	// ---- Animation / timing
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Animation")
	TObjectPtr<UAnimMontage> FireMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Animation", meta = (ClampMin = "0.01"))
	float FireMontagePlayRate = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Animation")
	FName FireMontageStartSection;

	/** GameplayEvent from the montage AnimNotify that launches the projectile (first of event / FireTime wins). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Animation", meta = (Categories = "Event.Boss"))
	FGameplayTag FireEventTag;

	/** Animation seconds (at play rate 1) from montage start to the launch. Fallback timer used when the event
	 *  does not arrive (always the case on a dedicated server). Keep it equal to the AnimNotify time. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Animation", meta = (ClampMin = "0.0", Units = "s"))
	float FireTime = 0.8f;

	// ---- Projectile
	/** Projectile class (mesh / trail). Make a Blueprint child of ANF_BossGravityWellProjectile to change the look. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Projectile")
	TSubclassOf<ANF_BossGravityWellProjectile> ProjectileClass;

	/** Optional mesh socket/bone the projectile starts from. Empty or missing uses MuzzleMeshOffset. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Projectile")
	FName MuzzleSocketName;

	/** Launch point in mesh space when MuzzleSocketName is not used. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Projectile")
	FVector MuzzleMeshOffset = FVector(0.0f, 200.0f, 300.0f);

	/** Horizontal distance in front of the boss (mesh front) where the projectile hits the ground.
	 *  With bUseTargetPlayerDistance this is only the fallback when no target player is found. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Projectile", meta = (ClampMin = "0.0", Units = "cm"))
	float TargetDistance = 1200.0f;

	/** Land at the target player's current horizontal distance (along the mesh front the boss turned to) instead of
	 *  the fixed TargetDistance, clamped to MinTargetDistance .. MaxTargetDistance. Target = nearest player in
	 *  FaceTargetRange at the turn. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Projectile")
	bool bUseTargetPlayerDistance = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Projectile", meta = (ClampMin = "0.0", Units = "cm", EditCondition = "bUseTargetPlayerDistance"))
	float MinTargetDistance = 1500.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Projectile", meta = (ClampMin = "0.0", Units = "cm", EditCondition = "bUseTargetPlayerDistance"))
	float MaxTargetDistance = 6000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Projectile", meta = (ClampMin = "1.0", Units = "cm/s"))
	float ProjectileSpeed = 2500.0f;

	/** Show a circular decal (ExplosionRadius) at the target from launch until the explosion. Its Progress
	 *  parameter fills 0 -> 1 over ExplosionDelay, so the circle is complete exactly when it explodes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Telegraph")
	bool bShowTargetTelegraph = true;

	/** Decal material for the explosion warning (needs a scalar "Progress"). Empty uses the boss's TelegraphDecalMaterial. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Telegraph")
	TObjectPtr<UMaterialInterface> TelegraphMaterial;

	// ---- Well (pull)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Well", meta = (ClampMin = "1.0", Units = "cm"))
	float WellRadius = 900.0f;

	/** Extra velocity toward the centre for players inside WellRadius. Below player run speed = escapable. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Well", meta = (ClampMin = "0.0", Units = "cm/s"))
	float PullStrength = 450.0f;

	/** Time from projectile launch to explosion (also the warning decal fill time). The well pulls from landing
	 *  until then, i.e. for ExplosionDelay - projectile travel time. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Well", meta = (ClampMin = "0.1", Units = "s"))
	float ExplosionDelay = 6.0f;

	/** Fraction of WellRadius around the centre where the pull fades to zero (prevents jitter at the centre). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Well", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float CenterDeadZoneRatio = 0.1f;

	/** Looping Niagara kept alive from landing until the explosion (removed at the explosion). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Well")
	TObjectPtr<UNiagaraSystem> WellNiagara;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Well")
	FVector WellNiagaraScale = FVector::OneVector;

	/** Simulation speed of WellNiagara (1 = authored speed, 1.5 = 50% faster). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Well", meta = (ClampMin = "0.01"))
	float WellNiagaraPlayRate = 1.5f;

	/** Optional Niagara float user parameter that receives WellRadius (e.g. "User.Radius"). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Well")
	FName WellNiagaraRadiusParameter;

	/** Draw the pull / explosion spheres with debug lines (server world, visible in PIE). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Well")
	bool bDrawDebugSphere = false;

	// ---- Explosion
	/** Damage radius at the explosion. 0 = same as WellRadius. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Explosion", meta = (ClampMin = "0.0", Units = "cm"))
	float ExplosionRadius = 0.0f;

	/** One-shot Niagara at the explosion. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Explosion")
	TObjectPtr<UNiagaraSystem> ExplosionNiagara;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Explosion")
	FVector ExplosionNiagaraScale = FVector::OneVector;

	/** Simulation speed of ExplosionNiagara (1 = authored speed, 1.5 = 50% faster). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Explosion", meta = (ClampMin = "0.01"))
	float ExplosionNiagaraPlayRate = 1.0f;

	/** Fallback when the boss combat data row has no Boss.Damage.GravityWell.Explosion entry. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Explosion", meta = (ClampMin = "0.0"))
	float Damage = 60.0f;

	/** Pause after the explosion before the pattern ends (StateTree moves on). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Gravity Well|Explosion", meta = (ClampMin = "0.0", Units = "s"))
	float RecoveryTime = 0.5f;

	// ---- Damage
	/** Optional override. Empty uses CommonDamageEffectClass from DA_NF_DamageGE (GE Manager). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	FGameplayTag DamageMagnitudeTag;

	// ---- Sound
	// Each sound is sent as the cue's SourceObject; the UNFGC_Sound child plays it on every client through
	// UNF_AudioSubsystem::PlaySFXAtLocation. Empty tag = no cue.

	/** Executed on every client when the black-hole projectile is fired, at the muzzle (GC_Boss_GravityWell_Fire). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag FireCueTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound")
	TObjectPtr<USoundBase> FireSound;

	/** Executed on every client when the black hole opens at the landing point (GC_Boss_GravityWell_WellStart). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag WellStartCueTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound")
	TObjectPtr<USoundBase> WellStartSound;

	/** Executed on every client when the black hole collapses and explodes, at the well centre (GC_Boss_GravityWell_Explode). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag ExplodeCueTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound")
	TObjectPtr<USoundBase> ExplodeSound;

private:
	void BeginTurn();
	void UpdateTurn();
	void StartFire();
	void Fire();
	void HandleProjectileLanded(ANF_BossGravityWellProjectile* Projectile, const FVector& Location);
	void Explode();
	void FinishPattern();
	bool CheckBossAlive();

	UFUNCTION()
	void HandleFireEvent(FGameplayEventData Payload);

	FVector GetMeshForward2D() const;
	FVector GetMuzzleLocation() const;
	FVector ProjectToGround(const FVector& Location) const;
	ANF_Player* FindNearestLivingPlayer() const;
	float ToGameTime(float AnimTime) const;
	static bool IsLivingPlayer(const ANF_Player* Player);

	bool bFired = false;
	bool bLanded = false;
	FVector WellCenter = FVector::ZeroVector;
	float TurnFromYaw = 0.0f;
	float TurnDeltaYaw = 0.0f;
	double TurnStartTime = 0.0;
	TWeakObjectPtr<ANF_Player> AimTarget;
	TWeakObjectPtr<ANF_BossGravityWellProjectile> SpawnedProjectile;
	TWeakObjectPtr<ANF_BossGravityWell> SpawnedWell;
	TWeakObjectPtr<ANF_BossLoopingNiagara> SpawnedWellNiagara;
	FTimerHandle PhaseTimer;
	FTimerHandle TurnTimer;
};
