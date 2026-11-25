#include "GAS/Effects/NFGE_OutOfCombatHeal.h"
#include "GAS/Tags/NFTag_Skill.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"

UNFGE_OutOfCombatHeal::UNFGE_OutOfCombatHeal()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	auto& Modifier = Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UNF_PlayerStatusAttribute::GetHealthAttribute();
	Modifier.ModifierOp = EGameplayModOp::AddBase;
	FSetByCallerFloat Magnitude;
	Magnitude.DataTag = NFTag_Skill::Data_OutOfCombatHeal;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Magnitude);
}
