#include "GAS/Effects/NFGE_ArmorDefence.h"
#include "GAS/Tags/NFTag_Armor.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"

UNFGE_ArmorDefence::UNFGE_ArmorDefence()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;

	const auto AddDefenceModifier = [this](const FGameplayAttribute& Attribute, const FGameplayTag& DataTag)
	{
		FGameplayModifierInfo& Modifier = Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = EGameplayModOp::AddBase;
		FSetByCallerFloat Magnitude;
		Magnitude.DataTag = DataTag;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Magnitude);
	};

	AddDefenceModifier(UNF_PlayerStatusAttribute::GetAdditionalDefenceAttribute(),
		NFTag_Armor::Data_Armor_BaseDefence);
	AddDefenceModifier(UNF_PlayerStatusAttribute::GetAdditionalDefence_HeadAttribute(),
		NFTag_Armor::Data_Armor_AdditionalDefence_Head);
	AddDefenceModifier(UNF_PlayerStatusAttribute::GetAdditionalDefence_BodyAttribute(),
		NFTag_Armor::Data_Armor_AdditionalDefence_Body);
	AddDefenceModifier(UNF_PlayerStatusAttribute::GetAdditionalDefence_LegAttribute(),
		NFTag_Armor::Data_Armor_AdditionalDefence_Leg);
}
