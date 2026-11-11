#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossPatternBase.h"
#include "NFGA_BossSpinLineStrike.generated.h"

class ANF_BossLineTelegraph;
class ANF_Player;
class UAnimMontage;
class UGameplayEffect;
class UMaterialInterface;
class UNiagaraSystem;

/**
 * Spin line strike. Repeats RepeatCount times:
 *   1) turn to a random yaw (TurnDuration)
 *   2) line warning from the boss toward the strike direction (actor yaw + StrikeYawOffset), then StrikeMontage
 *   3) StrikeDelay after the montage starts: line damage + explosion chain, warning removed
 *   4) wait for the montage to finish, then the next repetition
 * After the last repetition the boss turns back to its starting yaw and the pattern ends.
 * Defaults match Anim_SciFi_Scolopendra_Attack2_Stage1 (head slams toward mesh +Y about 15 m away at ~1.8 s).
 * Damage key: Boss.Damage.SpinLineStrike.Line (DamageDataTag).
 */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BossSpinLineStrike : public UNFGA_BossPatternBase
{
	GENERATED_BODY()

public:
	UNFGA_BossSpinLineStrike();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Server event when a repetition's strike montage starts. Parent implementation plays StrikeMontage. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Spin Line Strike|Presentation")
	void PlayStrikeMontage(int32 RepeatIndex);
	virtual void PlayStrikeMontage_Implementation(int32 RepeatIndex);

	/** Server event at the hit. Parent implementation plays the explosion chain along the line. Cosmetic only. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Spin Line Strike|Presentation")
	void PlayStrikeNiagara(int32 RepeatIndex, FVector Start, FVector End);
	virtual void PlayStrikeNiagara_Implementation(int32 RepeatIndex, FVector Start, FVector End);

	// ---- Repetition / facing
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "1", ClampMax = "20"))
	int32 RepeatCount = 8;

	/** Time to turn to each random yaw, and to turn back to the starting yaw at the end. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "0.0", Units = "s"))
	float TurnDuration = 0.4f;

	/** A new random yaw differs from the current one by at least this much, so every strike visibly moves. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "deg"))
	float MinTurnAngle = 30.0f;

	/** Pause after a montage ends before turning for the next strike. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "0.0", Units = "s"))
	float RepeatInterval = 0.2f;

	/** Warning shown this long before the montage starts (the warning also stays through the wind-up). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "0.0", Units = "s"))
	float WarningLeadTime = 0.0f;

	// ---- Strike
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|Animation")
	TObjectPtr<UAnimMontage> StrikeMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|Animation", meta = (ClampMin = "0.01"))
	float StrikeMontagePlayRate = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|Animation")
	FName StrikeMontageStartSection;

	/** Animation seconds (at play rate 1) from montage start to the hit. Attack2: head hits the ground at ~1.8 s. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|Animation", meta = (ClampMin = "0.0", Units = "s"))
	float StrikeDelay = 1.8f;

	/** Yaw from the actor forward to the strike direction. The centipede strikes toward mesh +Y (90°). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (Units = "deg"))
	float StrikeYawOffset = 90.0f;

	/** Distance from the boss to the near end of the line. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "0.0", Units = "cm"))
	float LineStartOffset = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "1.0", Units = "cm"))
	float LineLength = 1600.0f;

	/** Full line width. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "1.0", Units = "cm"))
	float LineWidth = 300.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "1.0", Units = "cm"))
	float LineHalfHeight = 300.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike")
	float Damage = 40.0f;

	/** Full-rectangle decal material. Defaults to M_BossLineTelegraph. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|VFX")
	TObjectPtr<UMaterialInterface> WarningMaterial;

	/** Small explosion repeated from the boss to the line end at the hit. Empty = no chain. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|VFX")
	TObjectPtr<UNiagaraSystem> ChainNiagaraSystem;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|VFX", meta = (ClampMin = "10.0", Units = "cm"))
	float ChainSpacing = 150.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|VFX", meta = (ClampMin = "0.0", Units = "s"))
	float ChainInterval = 0.02f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|VFX")
	FVector ChainScale = FVector::OneVector;

	/** Optional override. Empty uses CommonDamageEffectClass from DA_NF_DamageGE (GE Manager). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	FGameplayTag DamageMagnitudeTag;

private:
	void BeginRepetition();
	void ShowWarning();
	void StartStrike();
	void Strike();
	void FinishRepetition();
	void StartTurn(float TargetYaw, bool bFinalReturn);
	void UpdateTurn();
	void FinishPattern();
	void DestroyWarning();
	FVector ProjectToGround(const FVector& Location) const;
	float ToGameTime(float AnimTime) const;
	static bool IsLivingPlayer(ANF_Player* Player);

	int32 CurrentRepeatIndex = 0;
	float StartYaw = 0.0f;
	FVector LineStart = FVector::ZeroVector;
	FVector LineEnd = FVector::ZeroVector;
	FTransform LineBoxTransform;
	FVector LineExtent = FVector::ZeroVector;
	UPROPERTY(Transient) TObjectPtr<ANF_BossLineTelegraph> Warning;

	float TurnFromYaw = 0.0f;
	float TurnDeltaYaw = 0.0f;
	double TurnStartTime = 0.0;
	bool bTurnIsFinalReturn = false;
	double MontageStartTime = 0.0;

	FTimerHandle PhaseTimer;
	FTimerHandle TurnTimer;
};
