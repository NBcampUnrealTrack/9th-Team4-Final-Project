#include "GAS/Effects/NFGE_SkillCooldown.h"
#include "GAS/Tags/NFTag_Cooldown.h"

UNFGE_SkillCooldown::UNFGE_SkillCooldown()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	FSetByCallerFloat Duration;
	Duration.DataTag = NFTag_Cooldown::Data_Cooldown_Duration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(Duration);
	// 스킬마다 같은 GE를 적용해도 별개 효과로 유지한다. 고정 부여 태그는 없다.
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	StackingType = EGameplayEffectStackingType::None;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
}
