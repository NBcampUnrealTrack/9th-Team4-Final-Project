#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayEffectTypes.h"
#include "NF_SkillHitFeedbackComponent.generated.h"

struct FGameplayEffectSpec;

// 서버에서 이 액터가 준 실제 피해만 기존 공격자 히트마커 경로로 전달한다.
UCLASS(ClassGroup = (NF), BlueprintType, meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_SkillHitFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UNF_SkillHitFeedbackComponent();
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Skill|Hit Feedback")
	bool bEnableHitFeedback = true;
	// 같은 공격자의 다른 스킬/폭탄 사이에도 적용된다. 무기 알림 정책은 변경하지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Skill|Hit Feedback", meta = (ClampMin = "0.05", Units = "s"))
	float HitFeedbackInterval = 0.15f;
	// 원본 Spec/Context를 변경하지 않고 피해 출처를 소유 액터로 지정한다.
	static FGameplayEffectSpecHandle MakeOwnedDamageSpec(AActor* Owner, const FGameplayEffectSpecHandle& Spec);
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	friend class FNF_SkillHitFeedbackTest;
	void HandleDamageResolved(AActor* Source, AActor* Target, float HealthDamage, float ShieldDamage, const FGameplayEffectSpec& Spec);
	bool TryNotifyHit(AActor* Source, AActor* Target, float HealthDamage, float ShieldDamage, const FGameplayEffectSpec& Spec);
	FDelegateHandle DamageResolvedHandle;
};
