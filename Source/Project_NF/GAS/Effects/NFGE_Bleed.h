#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GameplayEffectExecutionCalculation.h"
#include "NFGE_Bleed.generated.h"

UCLASS()
class PROJECT_NF_API UNFExecCalc_BleedDamage : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

protected:
	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& Parameters,
		FGameplayEffectCustomExecutionOutput& Output) const override;
};

// ASC가 공격자별 스택·만료·주기 타이머를 관리한다. 수치는 GA가 Spec에 전달한다.
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGE_Bleed : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UNFGE_Bleed();
};
