#include "GAS/Effects/NFGE_LifeStealHeal.h"
#include "GAS/Tags/NFTag_Skill.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"

UNFGE_LifeStealHeal::UNFGE_LifeStealHeal()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	auto& Modifier = Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UNF_PlayerStatusAttribute::GetHealthAttribute();
	Modifier.ModifierOp = EGameplayModOp::AddBase;
	FSetByCallerFloat Magnitude;
	Magnitude.DataTag = NFTag_Skill::Data_LifeSteal_Heal;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Magnitude);
}
