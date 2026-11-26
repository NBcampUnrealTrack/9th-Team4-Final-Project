#pragma once

#include "CoreMinimal.h"
#include "GAS/Effects/NF_CommonDamageEffects.h"
#include "NFGE_ShieldBreakerDamage.generated.h"

// 기본 방어력·받는 피해 감소 계산 이후, 쉴드에만 패시브 보너스를 적용한다.
UCLASS()
class PROJECT_NF_API UNFExecCalc_ShieldBreakerDamage : public UNFExecCalc_CommonDamage
{
	GENERATED_BODY()

protected:
	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& Parameters,
		FGameplayEffectCustomExecutionOutput& Output) const override;
};

// 구형 공격용 GE 호환 클래스. 새 DA_NF_SkillGE 등록에는 NFGE_ShieldBreakerBonusDamage를 사용한다.
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGE_ShieldBreakerDamage : public UNFGE_CommonDamage
{
	GENERATED_BODY()

public:
	UNFGE_ShieldBreakerDamage();
};
