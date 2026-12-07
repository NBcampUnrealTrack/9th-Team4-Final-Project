#include "NFGE_ShieldBreakerBonusDamage.h"
#include "Common/GAS/Tags/NFTag_Skill.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"

UNFGE_ShieldBreakerBonusDamage::UNFGE_ShieldBreakerBonusDamage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	auto& Modifier = Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UNF_PlayerStatusAttribute::GetShieldAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;
	FSetByCallerFloat Magnitude;
	Magnitude.DataTag = NFTag_Skill::Data_ShieldBreaker_BonusDamage;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Magnitude);
}
