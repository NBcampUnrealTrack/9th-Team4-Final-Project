#pragma once

#include "CoreMinimal.h"
#include "NFGA_BossPatternBase.h"
#include "NFGA_BossThreatVolley.generated.h"

class ANF_BossAreaProjectile;
class ANF_Player;
class UGameplayEffect;
class UMaterialInterface;
class UAnimMontage;
class UNiagaraSystem;

/** Selects a random player in range, warns them, then fires a rotating aimed volley. */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BossThreatVolley : public UNFGA_BossPatternBase
{
	GENERATED_BODY()

public:
	UNFGA_BossThreatVolley();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Server event, once when the pre-fire warning starts (ChargeDuration + TelegraphDuration before the first shot).
	 * Parent implementation plays WarningMontage on relevant clients. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|ThreatVolley|Presentation")
	void PlayWarningMontage();
	virtual void PlayWarningMontage_Implementation();

	/** Server event on every shot. Parent implementation plays FireNiagaraSystem at each FireNiagaraSocketNames socket. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|ThreatVolley|Presentation")
	void PlayFireNiagara(int32 ShotIndex);
	virtual void PlayFireNiagara_Implementation(int32 ShotIndex);

	/** Played once when the warning starts, before the volley. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Warning Animation")
	TObjectPtr<UAnimMontage> WarningMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Warning Animation", meta = (ClampMin = "0.01"))
	float WarningMontagePlayRate = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Warning Animation")
	FName WarningMontageStartSection;

	/** Server event when firing starts (first shot). Parent implementation loops FireLoopMontage on relevant
	 * clients and returns the relay actor; the GA destroys it when firing ends (or the pattern is cancelled),
	 * which blends the montage out on every client. A BP override may return its own actor for the same cleanup. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|ThreatVolley|Presentation")
	AActor* PlayFireLoopMontage();
	virtual AActor* PlayFireLoopMontage_Implementation();

	/** Looped for the whole firing window (ProjectileFireDuration) instead of the idle pose.
	 * Default: AS_SciFi_Dino_Gunner_Attack9_Montage (raises both guns and recoils; start/end poses match). Empty = idle. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Fire Animation")
	TObjectPtr<UAnimMontage> FireLoopMontage;

	/** Higher = more recoils during the firing window (Attack9 at 1.4 ≈ one recoil every 1.67 s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Fire Animation", meta = (ClampMin = "0.01"))
	float FireLoopMontagePlayRate = 1.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Fire Animation")
	FName FireLoopMontageStartSection;

	/** Non-looping burst played on every shot at each socket below (muzzle flash). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Fire VFX")
	TObjectPtr<UNiagaraSystem> FireNiagaraSystem;

	/** Boss skeletal mesh sockets the fire Niagara plays at (e.g. the two launchers). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Fire VFX")
	TArray<FName> FireNiagaraSocketNames;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Fire VFX")
	FVector FireNiagaraScale = FVector::OneVector;

	/** Executed on every client at RoarTime into WarningMontage (the boss roars), at RoarSoundSocket.
	 * GC_Boss_ThreatVolley_Roar plays the sound by overriding Play Cue Sound. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag RoarCueTag;

	/** Montage seconds (at play rate 1) from WarningMontage start to the roar. Scaled by WarningMontagePlayRate. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Sound", meta = (ClampMin = "0.0", Units = "s"))
	float RoarTime = 1.5f;

	/** Boss mesh socket the roar plays at (e.g. the head). None or missing = boss location. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Sound")
	FName RoarSoundSocket;

	/** Executed on every client on each shot, at the first valid FireNiagaraSocketNames socket (boss location if none).
	 * GC_Boss_ThreatVolley_Fire plays the sound by overriding Play Cue Sound. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag FireCueTag;

	/** Executed on every client when each shot lands and deals damage, at the landing point.
	 * GC_Boss_ThreatVolley_Impact plays the sound by overriding Play Cue Sound. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|ThreatVolley|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag ImpactCueTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Pattern")
	float TargetRange = 3000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Pattern")
	float ChargeDuration = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Pattern")
	float TelegraphDuration = 2.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Pattern", meta = (ClampMin = "0.0", Units = "s"))
	float ProjectileFireDuration = 6.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Pattern")
	float ShotInterval = 0.3f;

	/** Warning decal shown at each shot's landing point. It fills and disappears exactly when that shot hits
	 * (damage + impact Niagara), so its lifetime is the shot's flight time. Empty uses the boss's TelegraphDecalMaterial. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Telegraph",
		meta = (DisplayName = "Threat Volley Telegraph Decal Material"))
	TObjectPtr<UMaterialInterface> ShotTelegraphMaterial = nullptr;

	/** The boss turns toward the selected target continuously for the whole pattern at this yaw speed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Pattern", meta = (ClampMin = "0.0", Units = "deg"))
	float TurnRateDegreesPerSecond = 45.0f;

	/** After the last shot the boss turns back to its pre-pattern yaw at this speed. The pattern (recovery)
	 * lasts until the turn back completes, so a large angle extends recovery beyond RecoveryDuration. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Pattern", meta = (ClampMin = "1.0", Units = "deg"))
	float ReturnTurnRateDegreesPerSecond = 90.0f;

	/** How often the facing is updated. Small values look smooth; 0.016 ≈ every frame at 60 FPS. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Pattern", meta = (ClampMin = "0.005", Units = "s"))
	float FacingUpdateInterval = 0.016f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Pattern")
	float ImpactRadius = 220.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Pattern")
	float ProjectileSpeed = 2000.0f;

	/**
	 * 예측 조준: 매 발을 대상의 현재 발밑이 아니라 "현재 이동 속도로 이 시간만큼 간 위치"에 떨어뜨린다.
	 * 한 방향으로 걷기만 해서는 피할 수 없게 한다. 0 = 사용 안 함(현재 발밑).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Pattern|Prediction", meta = (ClampMin = "0.0", Units = "s"))
	float LeadTargetTime = 0.0f;

	/** 예측으로 앞당기는 최대 거리(대시 등 순간 속도가 클 때 너무 멀리 찍히지 않게). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Pattern|Prediction", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxLeadDistance = 600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Recovery")
	float RecoveryDuration = 3.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Projectile")
	TSubclassOf<ANF_BossAreaProjectile> ProjectileClass;

	/** Optional override. Empty uses CommonDamageEffectClass from DA_NF_DamageGE (GE Manager). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	FGameplayTag DamageMagnitudeTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	float Damage = 25.0f;

private:
	void BeginAimedVolley();
	void FireNextProjectile();
	void StartFiring();
	void StopFireLoopMontage();
	void FinishPattern();
	void UpdateFacing();
	FVector GetFireSoundLocation() const;
	void PlayRoar();

	TWeakObjectPtr<ANF_Player> SelectedTarget;
	FTimerHandle FacingTimer;
	double LastFacingUpdateTime = 0.0;
	float PatternStartYaw = 0.0f;
	bool bReturningToStartYaw = false;
	int32 FiredProjectileCount = 0;
	FTimerHandle ChargeTimer;
	FTimerHandle TelegraphTimer;
	FTimerHandle ShotTimer;
	FTimerHandle RecoveryTimer;
	FTimerHandle RoarTimer;
	UPROPERTY(Transient)
	TObjectPtr<AActor> FireLoopVisual;
	float ElapsedFireTime = 0.0f;
};
