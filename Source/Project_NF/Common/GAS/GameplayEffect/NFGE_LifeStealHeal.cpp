#include "NFGE_LifeStealHeal.h"
#include "Common/GAS/Tags/NFTag_Skill.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"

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
