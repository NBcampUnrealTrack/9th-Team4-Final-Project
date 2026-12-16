#pragma once

#include "CoreMinimal.h"
#include "NFGA_BossPatternBase.h"
#include "NFGA_BossOuterShockwave.generated.h"

class UAnimMontage;
class UGameplayEffect;
class UNiagaraSystem;
class USoundBase;

/**
 * 외곽 충격파. 보스와 멀리 떨어져 있는 플레이어(구덩이 밖 등)를 압박한다. WaveCount번 반복:
 *   1) 아레나 중심을 둘러싼 고리(InnerSafeRadius ~ InnerSafeRadius + RingWidth)를 원형 경고 장판 여러 개로 덮는다
 *      (WarningDuration). 보스는 RoarMontage를 재생하고 WarningSound를 낸다.
 *   2) 경고가 끝나면 경고 원 안(XY 기준, 높이는 원 지면 ±HitHalfHeight)에 있는 플레이어에게 피해 + 충격파 Niagara/사운드.
 * 경고 원과 피해 범위는 같은 원이라, 경고가 보인 곳만 맞는다. 고리 안쪽(보스 가까이)은 안전하다.
 * WaveCount가 2 이상이면 홀수 번째 웨이브는 원 배치를 반 칸 돌려, 원 사이 틈에 서서 피하는 것을 막는다.
 * Damage key: Boss.Damage.OuterShockwave (DamageDataTag).
 */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BossOuterShockwave : public UNFGA_BossPatternBase
{
	GENERATED_BODY()

public:
	UNFGA_BossOuterShockwave();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	// ---- Area
	/** 아레나 중심(보스 아레나 박스 중심)에서 이 거리까지는 안전. 구덩이 안쪽 반경에 맞춘다. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave", meta = (ClampMin = "0.0", Units = "cm"))
	float InnerSafeRadius = 3000.0f;

	/** 위험 고리의 폭. 경고 원 하나의 지름이 된다. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave", meta = (ClampMin = "100.0", Units = "cm"))
	float RingWidth = 2000.0f;

	/** 이웃한 경고 원끼리 겹치는 비율(0 = 맞닿음, 0.3 = 지름의 30% 겹침). 클수록 원 사이 틈이 줄고 원 개수가 늘어난다. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave", meta = (ClampMin = "0.0", ClampMax = "0.8"))
	float CircleOverlap = 0.3f;

	/** 원 중심 지면 기준 위아래로 이만큼까지 맞는다(구덩이 밖 언덕 위 플레이어도 맞도록 넉넉하게). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave", meta = (ClampMin = "1.0", Units = "cm"))
	float HitHalfHeight = 1500.0f;

	// ---- Timing
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave", meta = (ClampMin = "1", ClampMax = "5"))
	int32 WaveCount = 2;

	/** 경고 장판이 보이는 시간. 이 시간이 끝나는 순간 피해가 들어간다. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave", meta = (ClampMin = "0.1", Units = "s"))
	float WarningDuration = 2.0f;

	/** 웨이브 사이 쉬는 시간. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave", meta = (ClampMin = "0.0", Units = "s"))
	float WaveInterval = 0.6f;

	/** 마지막 웨이브 뒤 패턴이 끝나기까지 기다리는 시간. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave", meta = (ClampMin = "0.0", Units = "s"))
	float RecoveryDuration = 1.0f;

	// ---- Presentation
	/** 웨이브마다 경고 시작에 재생(포효 등). 비우면 재생하지 않는다. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave|Animation")
	TObjectPtr<UAnimMontage> RoarMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave|Animation", meta = (ClampMin = "0.01"))
	float RoarMontagePlayRate = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave|Animation")
	FName RoarMontageStartSection;

	/** 피해 순간 각 경고 원 중심에서 터지는 Niagara(비우면 없음). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave|VFX")
	TObjectPtr<UNiagaraSystem> ImpactNiagaraSystem;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave|VFX")
	FVector ImpactNiagaraScale = FVector::OneVector;

	/** 경고 시작 사운드(보스 위치). Cue 태그가 비어 있으면 일반 GameplayCue.Sound로 재생. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave|Sound")
	TObjectPtr<USoundBase> WarningSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag WarningCueTag;

	/** 피해 순간 사운드. 원 여러 개에서 동시에 울리지 않도록 원 몇 개(ImpactSoundCount)에서만 재생한다. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave|Sound")
	TObjectPtr<USoundBase> ImpactSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag ImpactCueTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Outer Shockwave|Sound", meta = (ClampMin = "0"))
	int32 ImpactSoundCount = 4;

	// ---- Damage
	/** 보스 데이터 테이블에 Boss.Damage.OuterShockwave가 없을 때 쓰는 피해. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	float Damage = 40.0f;

	/** 보스 반대쪽(바깥)으로 밀어내는 힘. 0이면 밀지 않는다(지형 밖으로 날아가지 않게 기본은 0). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	float OutwardLaunchVelocity = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	float UpwardLaunchVelocity = 0.0f;

	/** true = 맞은 플레이어에게 보스 기절 효과도 준다. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	bool bApplyStun = false;

	/** Optional override. Empty uses CommonDamageEffectClass from DA_NF_DamageGE (GE Manager). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	FGameplayTag DamageMagnitudeTag;

	/** Optional override. Empty uses BossStunEffectClass from DA_NF_BossGE (GE Manager). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	TSubclassOf<UGameplayEffect> StunEffectClass;

private:
	float GetPlannedDuration() const;
	void BeginWave();
	void Strike();
	void FinishPattern();
	/** 이번 웨이브의 경고 원 중심(지면)들을 계산한다. */
	void BuildWaveCircles(const FVector& ArenaCenter, bool bHalfStepRotation);
	float GetCircleRadius() const { return FMath::Max(RingWidth, 100.0f) * 0.5f; }

	int32 CurrentWaveIndex = 0;
	TArray<FVector> WaveCircleCenters;
	FTimerHandle WaveTimer;
	FTimerHandle StrikeTimer;
};
