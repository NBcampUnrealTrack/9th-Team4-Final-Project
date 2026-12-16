#pragma once

#include "CoreMinimal.h"
#include "NFGA_BossPatternBase.h"
#include "NFGA_BossSpinLineStrike.generated.h"

class ANF_BossLineTelegraph;
class ANF_Player;
class UAnimMontage;
class UGameplayEffect;
class UMaterialInterface;
class UNiagaraSystem;
class USoundBase;

/**
 * Spin line strike. Repeats RepeatCount times:
 *   1) pick a living player (random, or nearest with bTargetNearestPlayer) and turn so the strike direction
 *      points at them (TurnDuration). The direction is locked when the warning appears, so the player can dodge.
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

	/**
	 * Server event when a repetition's strike montage starts (right after PlayStrikeMontage).
	 * Parent implementation executes WindupCueTag (GC_Boss_SpinLineStrike_Windup) with WindupSound on every client.
	 * Callable from Blueprint too; Location zero = WindupSoundSocket on the boss mesh, else the boss location.
	 */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "NF|Boss|Spin Line Strike|Sound")
	void PlayStrikeWindupSound(int32 RepeatIndex, FVector Location);
	virtual void PlayStrikeWindupSound_Implementation(int32 RepeatIndex, FVector Location);

	/**
	 * Server event at the moment the head hits the ground (StrikeDelay after the montage starts).
	 * Parent implementation executes ImpactCueTag (GC_Boss_SpinLineStrike_Impact) with ImpactSound on every client.
	 * Called with the line's far end (where the head lands). Callable from Blueprint; Location zero = boss location.
	 */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "NF|Boss|Spin Line Strike|Sound")
	void PlayStrikeImpactSound(int32 RepeatIndex, FVector Location);
	virtual void PlayStrikeImpactSound_Implementation(int32 RepeatIndex, FVector Location);

	// ---- Sound
	/** Played when each repetition's strike montage starts. Empty = none (the GC Blueprint may still play its own). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|Sound")
	TObjectPtr<USoundBase> WindupSound;

	/** Played when the head hits the ground, at the line's far end. Empty = none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|Sound")
	TObjectPtr<USoundBase> ImpactSound;

	/** Boss mesh socket used as the wind-up sound location. Empty/missing = boss location. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|Sound")
	FName WindupSoundSocket;

	/** Cue that receives WindupSound. Its GC (UNFGC_Sound child) can override Play Cue Sound for custom logic. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag WindupCueTag;

	/** Cue that receives ImpactSound. Its GC (UNFGC_Sound child) can override Play Cue Sound for custom logic. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag ImpactCueTag;

	// ---- Repetition / facing
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "1", ClampMax = "20"))
	int32 RepeatCount = 8;

	/** Time to turn toward each target, and to turn back to the starting yaw at the end. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "0.0", Units = "s"))
	float TurnDuration = 0.4f;

	/** true = every strike aims at the nearest living player; false = a random living player per strike. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike")
	bool bTargetNearestPlayer = false;

	/**
	 * 0~1. 매 타격마다 이 확률로 보스에게서 가장 먼(XY) 살아 있는 플레이어를 조준한다. 나머지는 위 규칙(무작위/가장 가까운)대로.
	 * 멀리서 버티는 플레이어도 압박받게 하는 용도. 0 = 사용 안 함.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FarthestTargetChance = 0.0f;

	/** Fallback only (no living player to aim at): a random yaw at least this far from the current facing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "deg"))
	float MinTurnAngle = 30.0f;

	/** Pause after a montage ends before turning for the next strike. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "0.0", Units = "s"))
	float RepeatInterval = 0.2f;

	/** Warning shown this long before the montage starts (the warning also stays through the wind-up). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike", meta = (ClampMin = "0.0", Units = "s"))
	float WarningLeadTime = 0.0f;

	/** true = the boss mesh stops blocking players from the strike montage start until the montage ends, so the
	 * slam does not shove players onto the boss or fling them. Blocking returns after each strike. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Spin Line Strike|Animation")
	bool bIgnorePlayersDuringStrike = true;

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
	ANF_Player* PickTargetPlayer() const;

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
