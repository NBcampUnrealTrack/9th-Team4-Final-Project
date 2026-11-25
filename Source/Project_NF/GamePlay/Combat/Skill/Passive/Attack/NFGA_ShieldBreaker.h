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

	// 전용 피해 GE에서 명중 시 호출한다. 기존 공통 피해 함수는 수정하지 않는다.
	static float GetDamageMultiplier(UAbilitySystemComponent* SourceASC);
	static FNF_ShieldBreakerDamageSplit SplitDamage(float Damage, float Shield, float ShieldMultiplier);

	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override { return false; }

protected:
	// 50을 입력하면 쉴드에 주는 피해만 1.5배가 된다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Shield Breaker",
		meta = (ClampMin = "0.0", Units = "%"))
	float ShieldDamageBonusPercent = 50.f;
};
