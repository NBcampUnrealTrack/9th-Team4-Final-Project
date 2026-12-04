#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossPatternBase.h"
#include "NFGA_BossSlamBurst.generated.h"

class ANF_BossLinearProjectile;
class ANF_Player;
class UAnimMontage;
class UGameplayEffect;
class UNiagaraSystem;
class USoundBase;

/**
 * Slam burst (HandWalker pattern 1). Repeats SlamCount times:
 *   1) optional: turn the mesh front (MeshForwardAxis) toward the nearest living player (TurnDuration)
 *   2) play SlamMontage; at ImpactTime the hand hits the ground
 *   3) every living player within ImpactDamageRadius of the impact point is hit once (no warning decal), then
 *      ProjectileCount projectiles fly out evenly around the impact point (8 = every 45°), no warning decal
 *   4) wait for the montage to end (+ SlamInterval), then the next slam
 * The boss actor never moves. Attack3 leaps ~4-5 m forward visually, so the impact point is taken from
 * ImpactMeshOffset in mesh space (default: 4 m ahead of the mesh origin along mesh +Y).
 * Damage keys: Boss.Damage.SlamBurst.Projectile (projectiles), Boss.Damage.SlamBurst.Impact (slam circle).
 */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BossSlamBurst : public UNFGA_BossPatternBase
{
	GENERATED_BODY()

public:
	UNFGA_BossSlamBurst();
	virtual void GetDamageDataTags(TArray<FGameplayTag>& OutTags) const override;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Server event when a slam's montage starts. Parent implementation plays SlamMontage. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Slam Burst|Presentation")
	void PlaySlamMontage(int32 SlamIndex);
	virtual void PlaySlamMontage_Implementation(int32 SlamIndex);

	/** Server event at each ground impact, after the projectiles are spawned. Use Spawn Replicated Boss Niagara. */
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Boss|Slam Burst|Presentation")
	void OnSlamImpact(int32 SlamIndex, FVector ImpactLocation);

	// ---- Repetition
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst", meta = (ClampMin = "1", ClampMax = "10"))
	int32 SlamCount = 3;

	/** Pause after a slam's montage ends before the next slam (turn included in the next slam). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst", meta = (ClampMin = "0.0", Units = "s"))
	float SlamInterval = 0.2f;

	// ---- Facing
	/** Before every slam, turn so the mesh front faces the nearest living player within FaceTargetRange. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Facing")
	bool bFaceNearestPlayer = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Facing", meta = (ClampMin = "1.0", Units = "cm"))
	float FaceTargetRange = 5000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Facing", meta = (ClampMin = "0.0", Units = "s"))
	float TurnDuration = 0.35f;

	/** The mesh's front in mesh (component) space. The HandWalker leaps along +Y. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Facing")
	FVector MeshForwardAxis = FVector(0.0f, 1.0f, 0.0f);

	// ---- Impact
	/** Animation seconds (at play rate 1) from montage start to the ground hit. Attack3 lands at ~1.70 s. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Impact", meta = (ClampMin = "0.0", Units = "s"))
	float ImpactTime = 1.7f;

	/** Impact point in mesh space, projected to the ground. Attack3's hand lands ~4-4.8 m along mesh +Y. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Impact")
	FVector ImpactMeshOffset = FVector(0.0f, 400.0f, 0.0f);

	/** Optional one-shot Niagara at the impact point. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Impact")
	TObjectPtr<UNiagaraSystem> ImpactNiagara;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Impact")
	FVector ImpactNiagaraScale = FVector::OneVector;

	// ---- Impact damage (small circle at the slam point, no warning decal)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Impact Damage")
	bool bApplyImpactDamage = true;

	/** 2D radius around the impact point. Every living player inside takes ImpactDamage once per slam. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Impact Damage", meta = (ClampMin = "1.0", Units = "cm", EditCondition = "bApplyImpactDamage"))
	float ImpactDamageRadius = 300.0f;

	/** Players this far above/below the impact point are outside the hit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Impact Damage", meta = (ClampMin = "1.0", Units = "cm", EditCondition = "bApplyImpactDamage"))
	float ImpactDamageHalfHeight = 700.0f;

	/** Key into the boss combat data row for the impact hit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Impact Damage", meta = (Categories = "Boss.Damage", EditCondition = "bApplyImpactDamage"))
	FGameplayTag ImpactDamageDataTag;

	/** Fallback when the boss combat data row has no ImpactDamageDataTag entry. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Impact Damage", meta = (ClampMin = "0.0", EditCondition = "bApplyImpactDamage"))
	float ImpactDamage = 40.0f;

	/** Draw the impact damage circle with debug lines (server world, visible in PIE). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Impact Damage", meta = (EditCondition = "bApplyImpactDamage"))
	bool bDrawImpactDebug = false;

	// ---- Projectiles
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile", meta = (ClampMin = "1", ClampMax = "64"))
	int32 ProjectileCount = 8;

	/** Yaw of the first projectile relative to the mesh front. 0 = one straight ahead; 22.5 = none straight ahead. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile", meta = (Units = "deg"))
	float ProjectileAngleOffset = 0.0f;

	/** Rotate the whole ring by this much more on every following slam (0 = same 8 directions every slam). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile", meta = (Units = "deg"))
	float ProjectileAngleStepPerSlam = 0.0f;

	/** Spawn distance from the impact point (keeps projectiles from starting inside the hand). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile", meta = (ClampMin = "0.0", Units = "cm"))
	float ProjectileSpawnRadius = 100.0f;

	/** Height above the ground; keep it inside player capsule height so they cannot simply walk under. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile", meta = (ClampMin = "0.0", Units = "cm"))
	float ProjectileHeight = 60.0f;

	/** Keep ProjectileHeight over the floor while flying: climbs steps/pit edges up to ProjectileMaxStepHeight and drops
	 *  down ledges, so the ring reaches players on another floor level. Taller walls still stop it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile")
	bool bProjectileFollowGround = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile", meta = (ClampMin = "0.0", Units = "cm", EditCondition = "bProjectileFollowGround"))
	float ProjectileMaxStepHeight = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile", meta = (ClampMin = "1.0", Units = "cm/s"))
	float ProjectileSpeed = 1200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile", meta = (ClampMin = "1.0", Units = "cm"))
	float ProjectileMaxDistance = 2500.0f;

	/** Hit sphere radius swept along the path. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile", meta = (ClampMin = "1.0", Units = "cm"))
	float ProjectileHitRadius = 60.0f;

	/** Fallback when the boss combat data row has no Boss.Damage.SlamBurst.Projectile entry. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile", meta = (ClampMin = "0.0"))
	float Damage = 30.0f;

	/** Projectiles fly straight until a living player comes within this distance (ahead of them), then turn toward
	 * that player. 0 = never home. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile", meta = (ClampMin = "0.0", Units = "cm"))
	float ProjectileHomingRadius = 300.0f;

	/** Horizontal turn speed while homing, in degrees per second. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile", meta = (ClampMin = "0.0"))
	float ProjectileHomingTurnRate = 360.0f;

	/** Visual/behaviour BP of ANF_BossLinearProjectile (mesh, hit Niagara, pierce). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Projectile")
	TSubclassOf<ANF_BossLinearProjectile> ProjectileClass;

	// ---- Animation
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Animation")
	TObjectPtr<UAnimMontage> SlamMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Animation", meta = (ClampMin = "0.01"))
	float SlamMontagePlayRate = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Animation")
	FName SlamMontageStartSection;

	/** Used only when SlamMontage is empty, so the timing still works without the animation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Slam Burst|Animation", meta = (ClampMin = "0.0", Units = "s"))
	float FallbackSlamLength = 2.8333f;

	// ---- Damage
	/** Optional override. Empty uses CommonDamageEffectClass from DA_NF_DamageGE (GE Manager). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	FGameplayTag DamageMagnitudeTag;

	// ---- Sound
	// Every sound below is picked at random on the server (same choice on every client) and sent as the cue's
	// SourceObject; the UNFGC_Sound child plays it through UNF_AudioSubsystem::PlaySFXAtLocation.

	/** Executed on every client before each slam (WarningSoundTime after the slam montage starts), at the boss.
	 * GC_Boss_SlamBurst_Warning. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag WarningCueTag;

	/** One is picked at random per slam (e.g. handwarning1~3). Empty = no warning sound. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound")
	TArray<TObjectPtr<USoundBase>> WarningSounds;

	/** Animation seconds (at play rate 1) from slam montage start to the warning sound. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound", meta = (ClampMin = "0.0", Units = "s"))
	float WarningSoundTime = 0.0f;

	/** Executed on every client once per slam when the ground is hit and the projectiles fly out, at the impact point.
	 * GC_Boss_SlamBurst_Impact. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag ImpactCueTag;

	/** One is picked at random per slam (e.g. handCrash). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound")
	TArray<TObjectPtr<USoundBase>> ImpactSounds;

	/** Executed on every client when the hand moves back after the slam (ReturnSoundTime), at the boss.
	 * GC_Boss_SlamBurst_Return. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag ReturnCueTag;

	/** One is picked at random per slam (e.g. handback1~2). Empty = no return sound. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound")
	TArray<TObjectPtr<USoundBase>> ReturnSounds;

	/** Animation seconds (at play rate 1) from slam montage start to the move back. Attack3 starts back at ~2.25 s. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Sound", meta = (ClampMin = "0.0", Units = "s"))
	float ReturnSoundTime = 2.25f;

private:
	void BeginSlam();
	void UpdateTurn();
	void StartSlamMontage();
	void Impact();
	void FinishSlam();
	void FireProjectiles(const FVector& Center, float BaseYaw);
	void ApplyImpactDamage(const FVector& Center);
	void PlayWarningSound();
	void PlayReturnSound();
	void PlayRandomSlamSound(const FGameplayTag& CueTag, const TArray<TObjectPtr<USoundBase>>& Sounds,
		const FVector& Location) const;
	FVector ComputeImpactPoint() const;
	FVector GetMeshForward2D() const;
	FVector ProjectToGround(const FVector& Location) const;
	ANF_Player* FindNearestLivingPlayer() const;
	float ToGameTime(float AnimTime) const;
	static bool IsLivingPlayer(const ANF_Player* Player);

	int32 CurrentSlamIndex = 0;
	double MontageStartTime = 0.0;
	float TurnFromYaw = 0.0f;
	float TurnDeltaYaw = 0.0f;
	double TurnStartTime = 0.0;
	TArray<TWeakObjectPtr<ANF_BossLinearProjectile>> Projectiles;
	FTimerHandle PhaseTimer;
	FTimerHandle TurnTimer;
	FTimerHandle WarningSoundTimer;
	FTimerHandle ReturnSoundTimer;
};
