#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GamePlay/Combat/Skill/Data/NF_SkillDataAsset.h"
#include "NF_SkillCastVisual.generated.h"

class UAnimMontage;
class UAnimInstance;
class UNiagaraComponent;
class UCurveFloat;

// @Owner: 이정준 (구현: Codex) | 2026-10-28
// 서버 시전 연출을 전달한다. 반복 몽타주는 GA 종료, 차징 몽타주는 차징 종료에 맞춰 정지한다.
UCLASS(NotBlueprintable, Transient)
class PROJECT_NF_API ANF_SkillCastVisual : public AActor
{
	GENERATED_BODY()
public:
	ANF_SkillCastVisual();
	static ANF_SkillCastVisual* SpawnForCast(AActor* Avatar, FName MeshName, UAnimMontage* Montage,
		float PlayRate, FName StartSection, FName AnimInstanceTag = NAME_None, bool bLoopUntilStopped = false, bool bStopOnEnd = false,
		UCurveFloat* PlayRateCurve = nullptr);
	static ANF_SkillCastVisual* SpawnForCharge(AActor* Avatar, const FNF_SkillChargeVisualSettings& Settings, float Duration);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
	void TryPlay();
	void TryPlayCharge();
	void StopCharge();
	float EvaluatePlayRate(float Elapsed) const;
	void UpdateMontagePlayRate();
	FTimerHandle PlayRateTimer;
	double LocalPlaybackStartTime = 0.0;
	float InitialPlaybackElapsed = 0.f;
	UPROPERTY(Replicated)
	TObjectPtr<UCurveFloat> PlayRateCurve;
	UPROPERTY(Replicated)
	bool bChargeVisual = false;
	UPROPERTY(Replicated)
	FNF_SkillChargeVisualSettings ChargeSettings;
	UPROPERTY(Replicated)
	float ChargeDuration = 0.f;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> ChargeComponent;
	FTimerHandle ChargeEndTimer;
	UPROPERTY(Replicated)
	TObjectPtr<UAnimMontage> Montage;
	UPROPERTY(Replicated)
	FName MeshName;
	UPROPERTY(Replicated)
	FName AnimInstanceTag;
	UPROPERTY(Replicated)
	float PlayRate = 1.f;
	UPROPERTY(Replicated)
	float StartPosition = 0.f;
	UPROPERTY(Replicated)
	double ServerStartTime = 0.0;
	UPROPERTY(Replicated)
	bool bHasSynchronizedTime = false;
	FTimerHandle RetryTimer;
	int32 RetryCount = 0;
	bool bPlayed = false;
	UPROPERTY(Replicated)
	bool bLoopUntilStopped = false;
	UPROPERTY(Replicated)
	bool bStopMontageOnEnd = false;
	TWeakObjectPtr<UAnimInstance> PlayingAnimInstance;
	int32 PlayingMontageInstanceID = INDEX_NONE;
};
