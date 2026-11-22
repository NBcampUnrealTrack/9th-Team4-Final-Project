#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossPatternBase.h"
#include "NFGA_BossRadialSlam.generated.h"

class ANF_BossLineTelegraph;
class ANF_Player;
class UAnimMontage;
class UGameplayEffect;
class UMaterialInterface;
class UNiagaraSystem;
class USoundBase;

/**
 * Radial slam. Repeats RepeatCount times, turning TurnStepDegrees between repetitions:
 *   1) circle warning centred CircleForwardOffset in front of the boss mesh (MeshForwardAxis) (CircleWarningDuration)
 *   2) slam montage; after StrikeDelay the circle is hit (damage + circle Niagara)
 *   3) three line warnings from the circle centre at LineAngles relative to the boss facing (LineWarningDuration)
 *   4) lines hit (damage + explosion chain), then the boss turns TurnStepDegrees (TurnDuration)
 * After the last repetition the boss turns back to its starting yaw and the pattern ends.
 * Damage keys: Boss.Damage.RadialSlam.Circle (DamageDataTag) and Boss.Damage.RadialSlam.Line (LineDamageDataTag).
 */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BossRadialSlam : public UNFGA_BossPatternBase
{
	GENERATED_BODY()

public:
	UNFGA_BossRadialSlam();
	virtual void GetDamageDataTags(TArray<FGameplayTag>& OutTags) const override;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Server event when a repetition's wind-up starts. Parent implementation plays SlamMontage. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Radial Slam|Presentation")
	void PlaySlamMontage(int32 RepeatIndex);
	virtual void PlaySlamMontage_Implementation(int32 RepeatIndex);

	/** Server event at the circle hit. Parent implementation replicates CircleImpactNiagara at the centre. Cosmetic only. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Radial Slam|Presentation")
	void PlayCircleNiagara(int32 RepeatIndex, FVector Center, float Radius);
	virtual void PlayCircleNiagara_Implementation(int32 RepeatIndex, FVector Center, float Radius);

	/** Server event at the line hit, once per line. Parent implementation plays the explosion chain. Cosmetic only. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Radial Slam|Presentation")
	void PlayLineNiagara(int32 RepeatIndex, int32 LineIndex, FVector Start, FVector End);
	virtual void PlayLineNiagara_Implementation(int32 RepeatIndex, int32 LineIndex, FVector Start, FVector End);

	/**
	 * Server event right before the slam hits the ground (same moment as PlaySlamMontage).
	 * Parent implementation executes WindupCueTag (GC_Boss_RadialSlam_Windup) with WindupSound on every client.
	 * Callable from Blueprint too; Location zero = WindupSoundSocket on the boss mesh, else the boss location.
	 */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "NF|Boss|Radial Slam|Sound")
	void PlaySlamWindupSound(int32 RepeatIndex, FVector Location);
	virtual void PlaySlamWindupSound_Implementation(int32 RepeatIndex, FVector Location);

	/**
	 * Server event at the moment the slam hits the ground (circle hit).
	 * Parent implementation executes ImpactCueTag (GC_Boss_RadialSlam_Impact) with ImpactSound on every client.
	 * Callable from Blueprint too; Location zero = the boss location.
	 */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "NF|Boss|Radial Slam|Sound")
	void PlaySlamImpactSound(int32 RepeatIndex, FVector Location);
	virtual void PlaySlamImpactSound_Implementation(int32 RepeatIndex, FVector Location);

	// ---- Sound
	/** Played right before the slam hits the ground, at the start of each repetition's slam montage. Empty = none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Sound")
	TObjectPtr<USoundBase> WindupSound;

	/** Played when the slam hits the ground (at the circle centre). Empty = none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Sound")
	TObjectPtr<USoundBase> ImpactSound;

	/** Boss mesh socket used as the wind-up sound location. Empty/missing = boss location. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Sound")
	FName WindupSoundSocket;

	/** Cue that receives WindupSound. Its GC (UNFGC_Sound child) can override Play Cue Sound for custom logic. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag WindupCueTag;

	/** Cue that receives ImpactSound. Its GC (UNFGC_Sound child) can override Play Cue Sound for custom logic. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag ImpactCueTag;

	/** Executed once when the lines hit (after the circle slam), at the circle centre where the lines start.
	 * GC_Boss_RadialSlam_Line plays its sound by overriding Play Cue Sound. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag LineCueTag;

	// ---- Repetition / facing
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam", meta = (ClampMin = "1", ClampMax = "10"))
	int32 RepeatCount = 3;

	/** Yaw added after each repetition (positive = clockwise seen from above). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam", meta = (Units = "deg"))
	float TurnStepDegrees = 120.0f;

	/** Time for each 120° step and for the final return to the starting yaw. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam", meta = (ClampMin = "0.0", Units = "s"))
	float TurnDuration = 0.6f;

	/** Pause after the line hit before the boss starts turning. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam", meta = (ClampMin = "0.0", Units = "s"))
	float RepeatInterval = 0.3f;

	/** The mesh's front (head direction) in mesh component space. Scolopendra faces +Y. Circle and lines use it,
	 * and it stays correct if the mesh component is rotated in the boss Blueprint. Zero = actor forward. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Facing")
	FVector MeshForwardAxis = FVector(0.0f, 1.0f, 0.0f);

	// ---- Circle
	/** Distance from the boss to the circle centre along the boss facing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Circle", meta = (Units = "cm"))
	float CircleForwardOffset = 300.0f;

	/** Circle radius. 250 = 5 m diameter. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Circle", meta = (ClampMin = "1.0", Units = "cm"))
	float CircleRadius = 250.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Circle", meta = (ClampMin = "0.01", Units = "s"))
	float CircleWarningDuration = 1.5f;

	/** Game seconds from SlamMontage start to the circle hit; independent of montage play rate. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Circle", meta = (ClampMin = "0.0", Units = "s"))
	float StrikeDelay = 0.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Circle")
	float CircleDamage = 50.0f;

	/** Circle decal. Empty uses the boss's TelegraphDecalMaterial. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Circle")
	TObjectPtr<UMaterialInterface> CircleWarningMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Circle")
	TObjectPtr<UNiagaraSystem> CircleImpactNiagara;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Circle")
	FVector CircleImpactNiagaraScale = FVector::OneVector;

	// ---- Lines
	/** Line directions from the circle centre, relative to the boss facing at that repetition. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Line")
	TArray<float> LineAngles = {0.0f, 120.0f, 240.0f};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Line", meta = (ClampMin = "1.0", Units = "cm"))
	float LineLength = 1500.0f;

	/** Full line width. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Line", meta = (ClampMin = "1.0", Units = "cm"))
	float LineWidth = 200.0f;

	/** Line warnings appear right after the circle hit and stay this long before the lines hit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Line", meta = (ClampMin = "0.01", Units = "s"))
	float LineWarningDuration = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Line")
	float LineDamage = 40.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Line", meta = (Categories = "Boss.Damage"))
	FGameplayTag LineDamageDataTag;

	/** Full-rectangle decal material (no circular mask). Defaults to M_BossLineTelegraph. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Line")
	TObjectPtr<UMaterialInterface> LineWarningMaterial;

	/** Small explosion repeated from the centre to each line end. Empty = no chain. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Line")
	TObjectPtr<UNiagaraSystem> LineChainNiagara;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Line", meta = (ClampMin = "10.0", Units = "cm"))
	float LineChainSpacing = 150.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Line", meta = (ClampMin = "0.0", Units = "s"))
	float LineChainInterval = 0.02f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Line")
	FVector LineChainScale = FVector::OneVector;

	// ---- Shared
	/** Players this far above/below the ground point are outside both circle and lines. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam", meta = (ClampMin = "1.0", Units = "cm"))
	float HitHalfHeight = 300.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Animation")
	TObjectPtr<UAnimMontage> SlamMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Animation", meta = (ClampMin = "0.01"))
	float SlamMontagePlayRate = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Radial Slam|Animation")
	FName SlamMontageStartSection;

	/** Optional override. Empty uses CommonDamageEffectClass from DA_NF_DamageGE (GE Manager). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	FGameplayTag DamageMagnitudeTag;

private:
	struct FLineArea
	{
		FVector Start;
		FVector End;
		FTransform BoxTransform;
		FVector Extent;
	};

	void BeginRepetition();
	void BeginWindup();
	void StrikeCircle();
	void StrikeLines();
	void AfterRepetition();
	void StartTurn(float TargetYaw, bool bFinalReturn);
	void UpdateTurn();
	void FinishPattern();
	void DestroyLineWarnings();
	FVector ProjectToGround(const FVector& Location) const;
	FVector GetMeshForward2D() const;
	static bool IsLivingPlayer(ANF_Player* Player);

	int32 CurrentRepeatIndex = 0;
	float StartYaw = 0.0f;
	FVector CircleCenter = FVector::ZeroVector;
	TArray<FLineArea> LineAreas;
	UPROPERTY(Transient) TArray<TObjectPtr<ANF_BossLineTelegraph>> LineWarnings;

	float TurnFromYaw = 0.0f;
	float TurnDeltaYaw = 0.0f;
	double TurnStartTime = 0.0;
	bool bTurnIsFinalReturn = false;

	FTimerHandle PhaseTimer;
	FTimerHandle TurnTimer;
};
