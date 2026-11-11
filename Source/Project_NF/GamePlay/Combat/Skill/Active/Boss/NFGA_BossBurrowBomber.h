#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossPatternBase.h"
#include "NFGA_BossBurrowBomber.generated.h"

class ANF_BossAreaProjectile;
class ANF_BossLineTelegraph;
class ANF_Player;
class UAnimMontage;
class UGameplayEffect;
class UMaterialInterface;

/**
 * Burrow bomber (centipede leap). Repeats RepeatCount times, picking a new random living player each time:
 *   1) turn so the leap direction (actor yaw + LeapYawOffset) faces the target (TurnDuration)
 *   2) path warning decal over the ground the bombs can hit, then LeapMontage plays
 *   3) while the body is in the air, bombs drop from the highest body point straight down to the ground
 * The leap animation keeps the actor in place (the mesh moves and returns), so the body position in the air is
 * read from LeapTrajectory: actor-space samples baked in the editor from the leap animation (method A).
 * The leap distance is fixed by the animation; a farther target only sets the direction.
 * After the last repetition the boss turns back to its starting yaw. Montages already playing on clients are
 * never stopped; a cancelled pattern only stops spawning bombs.
 */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BossBurrowBomber : public UNFGA_BossPatternBase
{
	GENERATED_BODY()

public:
	UNFGA_BossBurrowBomber();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Server event when a repetition's leap starts. Parent implementation plays LeapMontage on relevant clients. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Burrow Bomber|Presentation")
	void PlayLeapMontage(int32 RepeatIndex);
	virtual void PlayLeapMontage_Implementation(int32 RepeatIndex);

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

	/** Path warning shown after the turn and before the leap starts. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber", meta = (ClampMin = "0.0", Units = "s"))
	float PathWarningLeadTime = 0.5f;

	// ---- Leap animation + baked trajectory (method A)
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
	 * Re-bake whenever the leap animation, skeleton or mesh transform changes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Leap|Baked")
	TArray<FVector> LeapTrajectory;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Leap|Baked", meta = (ClampMin = "0.001", Units = "s"))
	float TrajectorySampleInterval = 0.05f;

	// ---- Bombs
	/** Bombs drop between these animation times (seconds at play rate 1). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Bomb", meta = (ClampMin = "0.0", Units = "s"))
	float BombDropStartTime = 1.05f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Bomb", meta = (ClampMin = "0.0", Units = "s"))
	float BombDropEndTime = 2.05f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Bomb", meta = (ClampMin = "1", ClampMax = "30"))
	int32 BombCount = 8;

	/** A bomb is skipped when the body is lower than this above the boss's ground at that moment. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Bomb", meta = (ClampMin = "0.0", Units = "cm"))
	float MinDropHeight = 150.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Bomb", meta = (ClampMin = "1.0", Units = "cm"))
	float BombRadius = 200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Bomb", meta = (ClampMin = "1.0"))
	float BombFallSpeed = 1500.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Bomb")
	float BombDamage = 30.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Bomb")
	TSubclassOf<ANF_BossAreaProjectile> BombProjectileClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Bomb")
	FGameplayTag BombImpactCueTag;

	// ---- Path warning
	/** Full-rectangle decal over the ground the bombs can hit. Defaults to M_BossLineTelegraph. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Warning")
	TObjectPtr<UMaterialInterface> PathWarningMaterial;

	/** Extra width beyond the bomb radius on both sides. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burrow Bomber|Warning", meta = (ClampMin = "0.0", Units = "cm"))
	float PathWidthMargin = 50.0f;

	/** Optional override. Empty uses CommonDamageEffectClass from DA_NF_DamageGE (GE Manager). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	FGameplayTag DamageMagnitudeTag;

private:
	void BeginRepetition();
	void ShowPathWarning();
	void StartLeap();
	void DropBomb(int32 BombIndex);
	void FinishLeap();
	void StartTurn(float TargetYaw, bool bFinalReturn);
	void UpdateTurn();
	void FinishPattern();
	void DestroyPathWarning();
	ANF_Player* PickRandomTarget() const;
	bool SampleTrajectory(float AnimTime, FVector& OutActorSpacePoint) const;
	FVector ProjectToGround(const FVector& Location) const;
	float GetLeapGameDuration() const;
	float ToGameTime(float AnimTime) const;
	static bool IsLivingPlayer(const ANF_Player* Player);

	int32 CurrentRepeatIndex = 0;
	float StartYaw = 0.0f;
	FTransform LeapTransform;
	UPROPERTY(Transient) TObjectPtr<ANF_BossLineTelegraph> PathWarning;

	float TurnFromYaw = 0.0f;
	float TurnDeltaYaw = 0.0f;
	double TurnStartTime = 0.0;
	bool bTurnIsFinalReturn = false;

	FTimerHandle PhaseTimer;
	FTimerHandle TurnTimer;
	TArray<FTimerHandle> BombTimers;
};
