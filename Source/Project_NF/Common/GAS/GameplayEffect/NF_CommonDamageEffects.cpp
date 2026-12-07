#include "NF_CommonDamageEffects.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"
#include "NFGE_TacticalSkills.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Enemy/Monster/GAS/Attribute/NF_MonsterAttributeSet.h"

UNFExecCalc_CommonDamage::UNFExecCalc_CommonDamage()
{
	// 피해 분배와 방어력은 대상 AttributeSet이 처리한다. 별도로 캡처/차감하지 않는다.
}

void UNFExecCalc_CommonDamage::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	const auto* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();
	const float Damage = ExecutionParams.GetOwningSpec().GetSetByCallerMagnitude(NFTag_BossCombat::Data_Damage, false, 0.f);
	if (!TargetASC || !FMath::IsFinite(Damage) || Damage <= 0.f) { return; }

	if (TargetASC->GetSet<UNF_MonsterAttributeSet>())
	{
		// 몬스터의 기존 피해 감소 경로는 유지한다.
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
			UNF_MonsterAttributeSet::GetIncomingDamageAttribute(), EGameplayModOp::Additive,
			Damage * NFGetSkillDamageMultiplier(TargetASC)));
	}
	else if (TargetASC->GetSet<UNF_PlayerStatusAttribute>())
	{
		// 팀 판정, 실드, 방어력, 피해 감소, 피격/사망 처리를 기존 플레이어 경로에 맡긴다.
		// 피해 감소를 여기서 곱하면 AttributeSet에서도 적용되어 중복 감소한다.
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
			UNF_PlayerStatusAttribute::GetInComingDamageAttribute(), EGameplayModOp::Additive, Damage));
	}
}

UNFGE_CommonDamage::UNFGE_CommonDamage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Executions.AddDefaulted_GetRef().CalculationClass = UNFExecCalc_CommonDamage::StaticClass();
}
