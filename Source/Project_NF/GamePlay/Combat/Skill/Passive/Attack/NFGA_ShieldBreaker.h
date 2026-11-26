#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Passive/NFGA_PassiveSkillBase.h"
#include "NFGA_ShieldBreaker.generated.h"

class UAbilitySystemComponent;

// 쉴드에 사용한 원래 피해를 제외한 나머지만 체력으로 넘긴다.
struct PROJECT_NF_API FNF_ShieldBreakerDamageSplit
{
	float ShieldDamage = 0.f;
	float HealthDamage = 0.f;
};

// 쉴드를 소모하는 구간에만 피해 보너스를 주는 장착형 패시브.
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_ShieldBreaker : public UNFGA_PassiveSkillBase
{
	GENERATED_BODY()

public:
	UNFGA_ShieldBreaker();

	UFUNCTION(BlueprintPure, Category = "NF|Shield Breaker")
	float GetShieldDamageBonusPercent() const;

	// 공격 시 보유 중인 패시브의 증가율을 합산한다. 테스트 ASC와 PlayerState ASC 모두 확인한다.
	static float GetDamageMultiplier(UAbilitySystemComponent* SourceASC);
	static FNF_ShieldBreakerDamageSplit SplitDamage(float Damage, float Shield, float ShieldMultiplier);
	// 공통 GE 전달 경로에서 원래 공격이 실제로 깎은 실드량을 전달한다.
	static void ApplyRegisteredBonus(UAbilitySystemComponent* SourceASC, UAbilitySystemComponent* TargetASC,
		const FGameplayEffectSpec& OriginalSpec, float ActualShieldDamage, float ShieldMultiplier);

	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override { return false; }

protected:
	// 50이면 실제 실드 피해의 50%를 추가 적용한다. 남은 실드까지만 적용하며 HP에는 영향을 주지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Shield Breaker",
		meta = (ClampMin = "0.0", Units = "%"))
	float ShieldDamageBonusPercent = 50.f;
};
