#include "NFGE_EliteKillMaxLevelBuff.h"

#include "Common/GAS/Attribute/NF_OffenseAttributeSet.h"
#include "Common/GAS/Tags/NFTag_Monster.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"

UNFGE_EliteKillMaxLevelBuff::UNFGE_EliteKillMaxLevelBuff()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FScalableFloat(60.0f);

	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	StackingType = EGameplayEffectStackingType::AggregateByTarget;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	StackLimitCount = 1;
	StackDurationRefreshPolicy = EGameplayEffectStackingDurationPolicy::RefreshOnSuccessfulApplication;

	const auto AddModifier = [this](const FGameplayAttribute& Attribute, const FGameplayTag& DataTag)
	{
		FSetByCallerFloat Magnitude;
		Magnitude.DataTag = DataTag;
		FGameplayModifierInfo& Modifier = Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = EGameplayModOp::AddBase;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Magnitude);
	};
	AddModifier(UNF_OffenseAttributeSet::GetAttackDamageBonusAttribute(), NFTag_Monster::Data_Monster_EliteKillAttackBonus);
	AddModifier(UNF_PlayerStatusAttribute::GetAdditionalDefenceAttribute(), NFTag_Monster::Data_Monster_EliteKillDefenceBonus);
}
