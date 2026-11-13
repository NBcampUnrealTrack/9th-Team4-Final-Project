#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_AttackPower.h"

#include "GAS/Manager/NF_GEManagerSubsystem.h"
#include "GAS/Data/NF_SkillGEDataAsset.h"
#include "GameplayEffect.h"
#include "GameFramework/Actor.h"
#include "GAS/Tags/NFTag_Skill.h"

UNFGA_AttackPower::UNFGA_AttackPower()
{
	GetMutableSkillDefaults().BuildCost = 1;
	MagnitudeTag = NFTag_Skill::Data_Weapon_AttackDamageBonus;
}

TSubclassOf<UGameplayEffect> UNFGA_AttackPower::ResolveStatEffect() const
{
	return UNF_GEManagerSubsystem::FindEffect(GetAvatarActorFromActorInfo(), &UNF_SkillGEDataAsset::AttackDamageBonusEffectClass);
}
