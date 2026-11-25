#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossPatternBase.h"
#include "NFGA_BossBurstCombo.generated.h"

class ANF_Player;
class UAnimMontage;
class UGameplayEffect;
class UMaterialInterface;
class UNiagaraSystem;

/** One warned circular hit of the combo, played with its own montage. */
USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_BossBurstComboStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0.01"))
	float PlayRate = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	FName StartSection;

	/** Animation seconds (at play rate 1) from montage start to the hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0.0", Units = "s"))
	float HitDelay = 0.6f;

	/** The warning decal appears this long before the montage starts; it fills and disappears at the hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Warning", meta = (ClampMin = "0.0", Units = "s"))
	float WarningLeadTime = 1.0f;

	/** Circle centre = boss + direction(actor yaw + CenterYawOffset) * CenterDistance. 0 distance = on the boss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (Units = "cm"))
	float CenterDistance = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (Units = "deg"))
	float CenterYawOffset = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "1.0", Units = "cm"))
	float Radius = 500.0f;

	/** Key into the boss row's PatternDamage; Damage is the fallback. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (Categories = "Boss.Damage"))
	FGameplayTag DamageTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage")
	float Damage = 40.0f;

	/** Optional one-shot Niagara at the circle centre on the hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX")
	TObjectPtr<UNiagaraSystem> HitNiagara;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX")
	FVector HitNiagaraScale = FVector::OneVector;
};

/**
 * Burst combo. Plays Steps in order; each step:
 *   warning decal (WarningLeadTime + HitDelay) -> montage -> circle damage + Niagara at HitDelay -> montage end.
 * Default steps (centipede Stage2): Attack4 front circle -> Attack5 circle on the boss -> Attack4 front circle.
 * The boss's front is mesh +Y (CenterYawOffset 90). Assign the montages in the Blueprint.
 * Damage keys: Boss.Damage.BurstCombo.Front / Boss.Damage.BurstCombo.Center.
 */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BossBurstCombo : public UNFGA_BossPatternBase
{
	GENERATED_BODY()

public:
	UNFGA_BossBurstCombo();
	virtual void GetDamageDataTags(TArray<FGameplayTag>& OutTags) const override;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Server event when a step's montage starts. Parent implementation plays the step montage. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Burst Combo|Presentation")
	void PlayStepMontage(int32 StepIndex);
	virtual void PlayStepMontage_Implementation(int32 StepIndex);

	/** Server event at a step's hit. Parent implementation plays the step's HitNiagara. Cosmetic only. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Burst Combo|Presentation")
	void PlayStepNiagara(int32 StepIndex, FVector Center, float Radius);
	virtual void PlayStepNiagara_Implementation(int32 StepIndex, FVector Center, float Radius);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burst Combo")
	TArray<FNF_BossBurstComboStep> Steps;

	/** Pause after a step's montage ends before the next step's warning. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burst Combo", meta = (ClampMin = "0.0", Units = "s"))
	float StepInterval = 0.0f;

	/** Players this far above/below the circle's ground point are outside it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burst Combo", meta = (ClampMin = "1.0", Units = "cm"))
	float HitHalfHeight = 300.0f;

	/** Circle decal. Defaults to M_BossCircleTelegraph. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burst Combo")
	TObjectPtr<UMaterialInterface> WarningMaterial;

	/** Executed on every client when each step's warning decal appears, at the circle centre.
	 * GC_Boss_BurstCombo_Warning plays the sound by overriding Play Cue Sound. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burst Combo|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag WarningCueTag;

	/** Executed on every client at each step's hit, at the circle centre.
	 * GC_Boss_BurstCombo_Hit plays the sound by overriding Play Cue Sound. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Burst Combo|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag HitCueTag;

	/** Optional override. Empty uses CommonDamageEffectClass from DA_NF_DamageGE (GE Manager). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	FGameplayTag DamageMagnitudeTag;

private:
	void BeginStep();
	void StartStepMontage();
	void HitStep();
	void FinishStep();
	FVector ProjectToGround(const FVector& Location) const;
	static bool IsLivingPlayer(ANF_Player* Player);
	static float ToGameTime(const FNF_BossBurstComboStep& Step, float AnimTime);

	int32 CurrentStepIndex = 0;
	FVector StepCenter = FVector::ZeroVector;
	double MontageStartTime = 0.0;
	FTimerHandle PhaseTimer;
};
