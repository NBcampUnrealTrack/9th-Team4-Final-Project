#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GameplayEffectExecutionCalculation.h"
#include "NF_CommonDamageEffects.generated.h"

// 원본 피해를 대상 IncomingDamage에 전달한다. 플레이어 팀 판정·방어력·실드 처리는 AttributeSet이 담당한다.
UCLASS()
class PROJECT_NF_API UNFExecCalc_CommonDamage
	: public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()
	
public:
	UNFExecCalc_CommonDamage();
	
protected:
	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams, FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;
};

// 실제 피해 적용할 때 GE
UCLASS()
class PROJECT_NF_API UNFGE_CommonDamage : public UGameplayEffect
{
	GENERATED_BODY()
	
public:
	UNFGE_CommonDamage();
};
