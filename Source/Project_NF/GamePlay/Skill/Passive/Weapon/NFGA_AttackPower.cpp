#include "NFGA_AttackPower.h"

#include "Common/GAS/GEManager/Data/NF_SkillGEDataAsset.h"
#include "Common/GAS/GEManager/NF_GEManagerSubsystem.h"
#include "GameplayEffect.h"
#include "Common/GAS/Tags/NFTag_Skill.h"

UNFGA_AttackPower::UNFGA_AttackPower()
{
	GetMutableSkillDefaults().BuildCost = 1;
	MagnitudeTag = NFTag_Skill::Data_Weapon_AttackDamageBonus;
}

TSubclassOf<UGameplayEffect> UNFGA_AttackPower::ResolveStatEffect() const
{
	return StatEffectClass ? StatEffectClass : UNF_GEManagerSubsystem::FindEffect(
		GetAvatarActorFromActorInfo(), &UNF_SkillGEDataAsset::AttackDamageBonusEffectClass);
}
