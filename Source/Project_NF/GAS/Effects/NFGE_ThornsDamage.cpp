#include "GAS/Effects/NFGE_ThornsDamage.h"
#include "AbilitySystemComponent.h"
#include "GAS/Effects/NFGE_TacticalSkills.h"
#include "GAS/Attributes/NF_MonsterAttributeSet.h"
#include "GAS/Attributes/NF_DeployableHealthAttribute.h"
#include "GAS/Tags/NFTag_Skill.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"
#include "GamePlay/Combat/Boss/NF_BossAttributeSet.h"

void UNFExec_ThornsDamage::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& Parameters,
	FGameplayEffectCustomExecutionOutput& Output) const
{
	const auto* ASC = Parameters.GetTargetAbilitySystemComponent();
	const float Damage = Parameters.GetOwningSpec().GetSetByCallerMagnitude(NFTag_Skill::Data_Damage_Reflected, false, 0);
	if (!ASC || !FMath::IsFinite(Damage) || Damage <= 0) { return; }
	FGameplayAttribute Attribute;
	float Multiplier = NFGetSkillDamageMultiplier(ASC);
	// Player IncomingDamage applies skill protection in its AttributeSet; do not reduce twice.
	if (ASC->GetSet<UNF_PlayerStatusAttribute>()) { Attribute = UNF_PlayerStatusAttribute::GetInComingDamageAttribute(); Multiplier = 1.f; }
	else if (ASC->GetSet<UNF_BossAttributeSet>()) { Attribute = UNF_BossAttributeSet::GetIncomingDamageAttribute(); }
	else if (ASC->GetSet<UNF_MonsterAttributeSet>()) { Attribute = UNF_MonsterAttributeSet::GetIncomingDamageAttribute(); }
	else if (ASC->GetSet<UNF_DeployableHealthAttribute>()) { Attribute = UNF_DeployableHealthAttribute::GetIncomingDamageAttribute(); }
	if (Attribute.IsValid()) { Output.AddOutputModifier(FGameplayModifierEvaluatedData(Attribute, EGameplayModOp::AddBase, Damage * Multiplier)); }
}

UNFGE_ThornsDamage::UNFGE_ThornsDamage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Executions.AddDefaulted_GetRef().CalculationClass = UNFExec_ThornsDamage::StaticClass();
}
