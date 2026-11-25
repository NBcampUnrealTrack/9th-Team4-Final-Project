#include "GAS/Effects/NFGE_ShieldBreakerDamage.h"
#include "AbilitySystemComponent.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"
#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_ShieldBreaker.h"

void UNFExecCalc_ShieldBreakerDamage::Execute_Implementation(
	const FGameplayEffectCustomExecutionParameters& Parameters, FGameplayEffectCustomExecutionOutput& Output) const
{
	FGameplayEffectCustomExecutionOutput BaseOutput;
	Super::Execute_Implementation(Parameters, BaseOutput);
	const auto* TargetASC = Parameters.GetTargetAbilitySystemComponent();
	const auto* Stats = TargetASC ? TargetASC->GetSet<UNF_PlayerStatusAttribute>() : nullptr;
	const float Multiplier = Stats ? UNFGA_ShieldBreaker::GetDamageMultiplier(
		Parameters.GetOwningSpec().GetContext().GetOriginalInstigatorAbilitySystemComponent()) : 1.f;

	if (!Stats || Multiplier <= 1.f)
	{
		for (const auto& Modifier : BaseOutput.GetOutputModifiers()) { Output.AddOutputModifier(Modifier); }
		return;
	}

	// 공통 계산 결과를 한 번만 분리한다. 이미 적용한 방어력·받피감을 다시 적용하지 않는다.
	float Damage = 0.f;
	const auto ShieldAttribute = UNF_PlayerStatusAttribute::GetShieldAttribute();
	const auto HealthAttribute = UNF_PlayerStatusAttribute::GetHealthAttribute();
	for (const auto& Modifier : BaseOutput.GetOutputModifiers())
	{
		if (Modifier.Attribute == ShieldAttribute || Modifier.Attribute == HealthAttribute)
		{
			Damage -= Modifier.Magnitude;
		}
		else { Output.AddOutputModifier(Modifier); }
	}

	const auto Split = UNFGA_ShieldBreaker::SplitDamage(Damage, Stats->GetShield(), Multiplier);
	if (Split.ShieldDamage > 0.f)
	{
		Output.AddOutputModifier(FGameplayModifierEvaluatedData(ShieldAttribute, EGameplayModOp::Additive, -Split.ShieldDamage));
	}
	if (Split.HealthDamage > 0.f)
	{
		Output.AddOutputModifier(FGameplayModifierEvaluatedData(HealthAttribute, EGameplayModOp::Additive, -Split.HealthDamage));
	}
}

UNFGE_ShieldBreakerDamage::UNFGE_ShieldBreakerDamage()
{
	// 부모의 공통 계산과 중복 실행하지 않도록 계산기를 교체한다.
	Executions.Reset();
	Executions.AddDefaulted_GetRef().CalculationClass = UNFExecCalc_ShieldBreakerDamage::StaticClass();
}
