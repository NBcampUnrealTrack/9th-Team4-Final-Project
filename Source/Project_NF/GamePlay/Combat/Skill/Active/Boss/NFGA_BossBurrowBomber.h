#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossPatternBase.h"
#include "NFGA_BossBurrowBomber.generated.h"

class ANF_BossHomingProjectile;
class ANF_BossLineTelegraph;
class ANF_Player;
class UAnimMontage;
class UGameplayEffect;
class UMaterialInterface;
class UNiagaraSystem;

/**
 * Burrow line strike (centipede leap). Repeats RepeatCount times, picking a new random living player each time:
 *   1) turn so the leap direction (actor yaw + LeapYawOffset) faces the target (TurnDuration)
 *   2) line warning over the ground the body travels across (PathStartTime..PathEndTime), then LeapMontage plays
 *   3) EmergeTime: the body bursts out of the ground -> EmergeCueTag (GC_Boss_BurrowBomber_Emerge, sound)
 *   4) LineStrikeTime: the whole line is hit at once (damage + explosion chain from path start to end)
 * The leap animation keeps the actor in place (the mesh moves and returns), so body positions come from
 * LeapTrajectory: actor-space samples baked in the editor from the leap animation.
 * After the last repetition the boss turns back to its starting yaw. Montages already playing on clients are
 * never stopped. Damage key: Boss.Damage.BurrowBomber.Bomb (DamageDataTag).
 * Arena missiles: at the start of every repetition, each living player inside the arena rectangle (centred on the
 * boss's location when the pattern started) gets MissilesPerPlayer homing missiles, MissileShotInterval apart.
 * They track for MissileLifetime, then explode in place. Damage key: Boss.Damage.BurrowBomber.Missile.
 * Missiles outlive a normally finished pattern; a cancelled pattern (e.g. boss defeated) destroys them.
 */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BossBurrowBomber : public UNFGA_BossPatternBase
{
	GENERATED_BODY()

public:
	UNFGA_BossBurrowBomber();
	virtual void GetDamageDataTags(TArray<FGameplayTag>& OutTags) const override;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Server event when a repetition's leap starts. Parent implementation plays LeapMontage on relevant clients. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Burrow Bomber|Presentation")
	void PlayLeapMontage(int32 RepeatIndex);
	virtual void PlayLeapMontage_Implementation(int32 RepeatIndex);

	/** Server event at the line hit, right before damage. Parent implementation plays the explosion chain
	 * from Start to End. Cosmetic only. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Burrow Bomber|Presentation")
	void PlayLineNiagara(int32 RepeatIndex, FVector Start, FVector End);
	virtual void PlayLineNiagara_Implementation(int32 RepeatIndex, FVector Start, FVector End);

	// ---- Repetition / targeting
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber", meta = (ClampMin = "1", ClampMax = "10"))
	int32 RepeatCount = 5;

	/** Only living players within this distance can be chosen as a repetition's target. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber", meta = (ClampMin = "1.0", Units = "cm"))
	float TargetRange = 4000.0f;

	/** Time to turn toward each new target, and to turn back to the starting yaw at the end. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber", meta = (ClampMin = "0.0", Units = "s"))
	float TurnDuration = 0.5f;

	/** Pause after a leap ends before turning toward the next target. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber", meta = (ClampMin = "0.0", Units = "s"))
	float RepeatInterval = 0.3f;

	/** Line warning shown after the turn and before the leap starts (it stays until the line hits). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber", meta = (ClampMin = "0.0", Units = "s"))
	float PathWarningLeadTime = 0.5f;

	// ---- Leap animation + baked trajectory
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Leap")
	TObjectPtr<UAnimMontage> LeapMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Leap", meta = (ClampMin = "0.01"))
	float LeapMontagePlayRate = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Leap")
	FName LeapMontageStartSection;

	/** Yaw from the actor's forward to the leap direction. Baked with the trajectory (the centipede leaps toward
	 * mesh +Y, i.e. 90°). The boss turns so that actor yaw + this offset faces the target. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Leap", meta = (Units = "deg"))
	float LeapYawOffset = 90.0f;

	/** Baked: highest body point per sample, in actor space (X forward, Z up), at animation time i * interval.
	 * Re-bake whenever the leap animation, skeleton or mesh transform (including scale) changes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Leap|Baked")
	TArray<FVector> LeapTrajectory;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Leap|Baked", meta = (ClampMin = "0.001", Units = "s"))
	float TrajectorySampleInterval = 0.05f;

	// ---- Line strike over the leap path
	/** The line covers the ground under the body between these animation times (seconds at play rate 1). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line", meta = (ClampMin = "0.0", Units = "s"))
	float PathStartTime = 0.7f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line", meta = (ClampMin = "0.0", Units = "s"))
	float PathEndTime = 2.25f;

	/** Animation time (play rate 1) when the whole line is hit. Default: right after the body dives back in. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line", meta = (ClampMin = "0.0", Units = "s"))
	float LineStrikeTime = 2.3f;

	/** Extra length added to both ends of the path. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line", meta = (ClampMin = "0.0", Units = "cm"))
	float LineEndPadding = 200.0f;

	/** The body only travels as far as the leap animation (~28 m at mesh scale 3). When the target stands farther
	 *  along the leap direction (at warning time), extend the warned line and explosion chain to reach them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line")
	bool bExtendLineToTarget = true;

	/** Upper limit of the extended line, measured from the boss along the leap direction (before LineEndPadding). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line", meta = (ClampMin = "0.0", Units = "cm", EditCondition = "bExtendLineToTarget"))
	float MaxExtendedLineLength = 6000.0f;

	/** Full line width. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line", meta = (ClampMin = "1.0", Units = "cm"))
	float LineWidth = 500.0f;

	/** Players this far above/below the line are not hit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line", meta = (ClampMin = "1.0", Units = "cm"))
	float LineHalfHeight = 300.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line")
	float LineDamage = 30.0f;

	/** Full-rectangle decal over the line. Defaults to M_BossLineTelegraph. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line")
	TObjectPtr<UMaterialInterface> PathWarningMaterial;

	/** Small explosion repeated from the path start to its end at the hit. Empty = no chain. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line|VFX")
	TObjectPtr<UNiagaraSystem> ChainNiagaraSystem;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line|VFX", meta = (ClampMin = "10.0", Units = "cm"))
	float ChainSpacing = 150.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line|VFX", meta = (ClampMin = "0.0", Units = "s"))
	float ChainInterval = 0.02f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Line|VFX")
	FVector ChainScale = FVector::OneVector;

	// ---- Emerge sound
	/** Animation time (play rate 1) when the body bursts out of the ground. Negative = auto: the first baked
	 * trajectory sample above the ground (Z >= 0). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Sound", meta = (Units = "s"))
	float EmergeTime = -1.0f;

	/** Executed on every client at EmergeTime, at the ground point where the body comes out.
	 * GC_Boss_BurrowBomber_Emerge plays the sound by overriding Play Cue Sound. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag EmergeCueTag;

	// ---- Arena homing missiles (fired at the start of every repetition)
	/** Every repetition, each living player inside the arena rectangle gets MissilesPerPlayer homing missiles. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile")
	bool bFireArenaMissiles = true;

	/** Arena centre = the boss location when the pattern starts + this world-space XY offset. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (Units = "cm", EditCondition = "bFireArenaMissiles"))
	FVector2D ArenaCenterOffset = FVector2D::ZeroVector;

	/** Half size of the world-axis-aligned arena rectangle (X, Y). Height is not checked. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (Units = "cm", EditCondition = "bFireArenaMissiles"))
	FVector2D ArenaHalfExtent = FVector2D(4000.0f, 4000.0f);

	/** Draws the arena rectangle for a few seconds when the pattern starts (PIE/dev builds only). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (EditCondition = "bFireArenaMissiles"))
	bool bDrawArenaDebug = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (EditCondition = "bFireArenaMissiles"))
	TSubclassOf<ANF_BossHomingProjectile> MissileClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (ClampMin = "1", ClampMax = "10", EditCondition = "bFireArenaMissiles"))
	int32 MissilesPerPlayer = 3;

	/** Time between a player's missiles. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (ClampMin = "0.0", Units = "s", EditCondition = "bFireArenaMissiles"))
	float MissileShotInterval = 0.2f;

	/** Tracking time; afterwards the missile explodes where it is (in the air), still damaging players in range. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (ClampMin = "0.1", Units = "s", EditCondition = "bFireArenaMissiles"))
	float MissileLifetime = 5.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (ClampMin = "1.0", Units = "cm/s", EditCondition = "bFireArenaMissiles"))
	float MissileSpeed = 600.0f;

	/** A player this close makes the missile explode. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (ClampMin = "1.0", Units = "cm", EditCondition = "bFireArenaMissiles"))
	float MissileDetectionRadius = 120.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (ClampMin = "1.0", Units = "cm", EditCondition = "bFireArenaMissiles"))
	float MissileExplosionRadius = 300.0f;

	/** Upward launch applied to players caught in an explosion (with the boss airborne GE). 0 = no airborne. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (ClampMin = "0.0", EditCondition = "bFireArenaMissiles"))
	float MissileAirborneLaunchVelocity = 650.0f;

	/** Fallback when DT_BossCombat has no Boss.Damage.BurrowBomber.Missile entry. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (EditCondition = "bFireArenaMissiles"))
	float MissileDamage = 20.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (Categories = "Boss.Damage", EditCondition = "bFireArenaMissiles"))
	FGameplayTag MissileDamageDataTag;

	/** Boss mesh socket the missiles launch from. Empty/missing = boss location + MissileLaunchOffset. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (EditCondition = "bFireArenaMissiles"))
	FName MissileLaunchSocket;

	/** World-space offset added to the launch point. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Missile", meta = (Units = "cm", EditCondition = "bFireArenaMissiles"))
	FVector MissileLaunchOffset = FVector(0.0f, 0.0f, 300.0f);

	/** Optional override. Empty uses CommonDamageEffectClass from DA_NF_DamageGE (GE Manager). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	FGameplayTag DamageMagnitudeTag;

private:
	void BeginRepetition();
	void StartArenaMissiles();
	void FireArenaMissileWave();
	bool IsInArena(const FVector& Location) const;
	void ShowPathWarning();
	void StartLeap();
	void PlayEmerge();
	void StrikeLine();
	void FinishLeap();
	void StartTurn(float TargetYaw, bool bFinalReturn);
	void UpdateTurn();
	void FinishPattern();
	void DestroyPathWarning();
	ANF_Player* PickRandomTarget() const;
	bool SampleTrajectory(float AnimTime, FVector& OutActorSpacePoint) const;
	float ResolveEmergeTime() const;
	FVector ProjectToGround(const FVector& Location) const;
	float GetLeapGameDuration() const;
	float ToGameTime(float AnimTime) const;
	static bool IsLivingPlayer(const ANF_Player* Player);

	int32 CurrentRepeatIndex = 0;
	float StartYaw = 0.0f;
	TWeakObjectPtr<ANF_Player> CurrentTarget;
	FTransform LeapTransform;
	bool bHasLine = false;
	FVector LineStart = FVector::ZeroVector;
	FVector LineEnd = FVector::ZeroVector;
	FTransform LineBoxTransform;
	FVector LineExtent = FVector::ZeroVector;
	UPROPERTY(Transient) TObjectPtr<ANF_BossLineTelegraph> PathWarning;

	float TurnFromYaw = 0.0f;
	float TurnDeltaYaw = 0.0f;
	double TurnStartTime = 0.0;
	bool bTurnIsFinalReturn = false;

	FTimerHandle PhaseTimer;
	FTimerHandle TurnTimer;
	FTimerHandle EmergeTimer;
	FTimerHandle StrikeTimer;
	FTimerHandle MissileTimer;

	FVector ArenaCenter = FVector::ZeroVector;
	TArray<TWeakObjectPtr<ANF_Player>> MissileTargets;
	int32 MissileWavesFired = 0;
	TArray<TWeakObjectPtr<ANF_BossHomingProjectile>> Missiles;
};
