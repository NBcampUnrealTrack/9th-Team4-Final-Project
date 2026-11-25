#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossPatternBase.h"
#include "NFGA_BossLineStrike.generated.h"

class ANF_BossLineTelegraph;
class UAnimMontage;
class UNiagaraSystem;

/** Repeats StrikeCount times: pick a random living player in TargetRange, turn toward them, warn, then strike
 * one line per LineAngles entry (default -30/0/+30 deg) at once. Without a target the boss's current facing is used. */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BossLineStrike : public UNFGA_BossPatternBase
{
	GENERATED_BODY()
public:
	UNFGA_BossLineStrike();
protected:
	/** Server event after the warning. Parent implementation plays ShotMontage on relevant clients. */
	UFUNCTION(BlueprintNativeEvent, Category="NF|Boss|Line Strike|Presentation")
	void PlayStrikeMontage();
	virtual void PlayStrikeMontage_Implementation();

	/** Server event at impact. Parent implementation replicates a burst at LaunchEffectSocket.
	 * This is cosmetic only: BP delays here do not delay damage. Use StrikeDelay for timing.
	 */
	UFUNCTION(BlueprintNativeEvent, Category="NF|Boss|Line Strike|Presentation")
	void PlayStrikeNiagara();
	virtual void PlayStrikeNiagara_Implementation();

	/** Server event at impact, once per line, right before damage. Parent implementation plays
	 * ChainNiagaraSystem as small explosions from the boss (Start) to the line end, one after another.
	 * Cosmetic only: damage is applied to the whole line at once, independent of this chain. */
	UFUNCTION(BlueprintNativeEvent, Category="NF|Boss|Line Strike|Presentation")
	void PlayLineExplosionChain(int32 LineIndex, FVector Start, FVector End);
	virtual void PlayLineExplosionChain_Implementation(int32 LineIndex, FVector Start, FVector End);

	virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	/** Each cycle picks one random living player within this 2D range (cm) and aims at them.
	 * No player in range: the lines use the boss's current facing instead (the pattern is never skipped). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike", meta=(ClampMin="1", Units="cm"))
	float TargetRange = 3000.f;
	/** Yaw offsets (degrees) from the aim direction; one line per entry, all fired at the same time. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike")
	TArray<float> LineAngles = { -30.f, 0.f, 30.f };
	/** Line length from the boss (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike", meta=(ClampMin="1", Units="cm"))
	float LineLength = 3000.f;
	/** Skip this much of each line next to the boss (cm). 0 = lines start at the boss centre. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike", meta=(ClampMin="0", Units="cm"))
	float LineStartOffset = 0.f;
	/** Full width in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike", meta=(ClampMin="1"))
	float StrikeWidth = 200.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike", meta=(ClampMin="1"))
	float StrikeHalfHeight = 200.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike", meta=(ClampMin="0.01"))
	float WarningDuration = 2.f;
	/** Target -> turn -> warning -> strike cycles per activation. The target is re-selected every cycle. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike", meta=(ClampMin="1", ClampMax="10"))
	int32 StrikeCount = 4;
	/** Pause after a strike before the next cycle (targeting/turn) starts. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike", meta=(ClampMin="0.0", Units="s"))
	float StrikeInterval = 0.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike", meta=(ClampMin="0"))
	float Damage = 40.f;
	/** Turn the boss toward the cycle's target before the warning appears. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike|Facing")
	bool bFaceTarget = true;
	/** Seconds to turn toward the target (eased). 0 = snap. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike|Facing", meta=(ClampMin="0.0", Units="s"))
	float TurnDuration = 0.3f;
	/** The mesh's front in mesh (component) space (Dino faces +Y). Stays correct if the mesh component is rotated. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike|Facing")
	FVector MeshForwardAxis = FVector(0.f, 1.f, 0.f);

	/** Use a full-rectangle deferred decal material, without a circular opacity mask. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike")
	TObjectPtr<UMaterialInterface> WarningMaterial;

	/** Starts after WarningDuration. The warning remains visible until the strike. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Launch Animation")
	TObjectPtr<UAnimMontage> ShotMontage;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Launch Animation", meta=(ClampMin="0.01"))
	float ShotMontagePlayRate = 1.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Launch Animation")
	FName ShotMontageStartSection;
	/** Game seconds from montage start to socket VFX and damage; independent of montage play rate. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Launch Animation", meta=(ClampMin="0.0", Units="s"))
	float StrikeDelay = 0.f;

	/** Optional. Starts when ShotMontage begins blending out and walks the boss back to its origin
	 * (Dino: AS_SciFi_Dino_Gunner_Walk_B_RM_Montage). The montage needs the "NF Boss Root Return" notify state
	 * over its whole length. The next strike (and the end of the pattern) waits until it starts blending out.
	 * Empty = old behavior (next strike after StrikeInterval). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Return Animation")
	TObjectPtr<UAnimMontage> ReturnMontage;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Return Animation", meta=(ClampMin="0.01"))
	float ReturnMontagePlayRate = 1.f;

	/** Non-looping burst at the socket's world transform at strike time. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Launch VFX")
	TObjectPtr<UNiagaraSystem> LaunchNiagaraSystem;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Launch VFX")
	FName LaunchEffectSocket;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Launch VFX")
	FVector LaunchEffectLocalOffset = FVector::ZeroVector;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Launch VFX")
	FRotator LaunchEffectLocalRotation = FRotator::ZeroRotator;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Launch VFX")
	FVector LaunchNiagaraScale = FVector::OneVector;

	/** Small non-looping explosion repeated along each line, from the boss to the line end. Empty = no chain. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Explosion Chain")
	TObjectPtr<UNiagaraSystem> ChainNiagaraSystem;
	/** Distance between explosions. Line length / spacing decides how many explosions play. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Explosion Chain", meta=(ClampMin="10.0", Units="cm"))
	float ChainSpacing = 150.f;
	/** Delay between consecutive explosions. Keep it small so the whole line reads as one simultaneous hit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Explosion Chain", meta=(ClampMin="0.0", Units="s"))
	float ChainInterval = 0.02f;
	/** Skip this much of the line next to the boss before the first explosion. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Explosion Chain", meta=(ClampMin="0.0", Units="cm"))
	float ChainStartOffset = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Explosion Chain")
	FVector ChainNiagaraScale = FVector::OneVector;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Explosion Chain", meta=(Units="cm"))
	float ChainZOffset = 0.f;
	/** Re-trace the floor at every explosion so the chain follows slopes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Explosion Chain")
	bool bChainSnapToGround = true;

	/** Executed on every client once per cycle when the line warnings are created, at the boss's ground point.
	 * GC_Boss_LineStrike_Warning plays the sound by overriding Play Cue Sound. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike|Sound", meta=(Categories="GameplayCue"))
	FGameplayTag WarningCueTag;
	/** Executed on every client once per cycle when the lines strike, at the boss's ground point.
	 * GC_Boss_LineStrike_Strike plays the sound by overriding Play Cue Sound. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Boss|Line Strike|Sound", meta=(Categories="GameplayCue"))
	FGameplayTag StrikeCueTag;
private:
	void BeginCycle();
	void UpdateTurn();
	void BeginWarning();
	FVector GetMeshForward2D() const;
	class ANF_Player* PickRandomTargetInRange() const;
	void BeginStrikeWindup();
	void Strike();
	void BeginReturn();
	/** Next cycle, or EndAbility after the last strike. */
	void ContinueAfterStrike();
	void ClearCurrentStrike();
	double WindupStartTime = 0.0;
	double LastStrikeTime = 0.0;
	FTimerHandle ReturnTimer;
	FTimerHandle ReturnEndTimer;
	int32 CurrentStrikeIndex = 0;
	FTimerHandle NextStrikeTimer;
	FTimerHandle TurnTimer;
	float AimYaw = 0.f;
	float TurnFromYaw = 0.f;
	float TurnDeltaYaw = 0.f;
	double TurnStartTime = 0.0;
	TArray<FTransform> StrikeTransforms;
	TArray<FVector> StrikeExtents;
	TArray<FVector> StrikeStarts;
	TArray<FVector> StrikeEnds;
	FVector StrikeOrigin = FVector::ZeroVector;
	UPROPERTY(Transient) TArray<TObjectPtr<ANF_BossLineTelegraph>> Warnings;
	FTimerHandle WarningTimer;
	FTimerHandle StrikeTimer;
};
