#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GamePlay/Combat/Skill/Data/NF_SkillDataAsset.h"
#include "NF_SkillCastVisual.generated.h"

class UAnimMontage;
class UNiagaraComponent;

// @Owner: 이정준 (구현: Codex) | 2026-10-28
// 서버 확정 시전 연출을 클라이언트에 전달한다. 몽타주는 독립 재생, 차징 Niagara는 시전 수명에 종속된다.
UCLASS(NotBlueprintable, Transient)
class PROJECT_NF_API ANF_SkillCastVisual : public AActor
{
	GENERATED_BODY()
public:
	ANF_SkillCastVisual();
	static ANF_SkillCastVisual* SpawnForCast(AActor* Avatar, FName MeshName, UAnimMontage* Montage,
		float PlayRate, FName StartSection, FName AnimInstanceTag = NAME_None);
	static ANF_SkillCastVisual* SpawnForCharge(AActor* Avatar, const FNF_SkillChargeVisualSettings& Settings, float Duration);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
	void TryPlay();
	void TryPlayCharge();
	void StopCharge();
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
};
