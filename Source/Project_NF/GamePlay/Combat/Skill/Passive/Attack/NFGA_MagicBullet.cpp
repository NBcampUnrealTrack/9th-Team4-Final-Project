#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_MagicBullet.h"

#include "GAS/Manager/NF_GEManagerSubsystem.h"
#include "GAS/Data/NF_SkillGEDataAsset.h"
#include "GameplayEffect.h"
#include "GameFramework/Actor.h"
#include "GAS/Tags/NFTag_Skill.h"

UNFGA_MagicBullet::UNFGA_MagicBullet()
{
	GetMutableSkillDefaults().BuildCost = 3;
	MagnitudeTag = NFTag_Skill::Data_Weapon_LastRoundMultiplier;
}

TSubclassOf<UGameplayEffect> UNFGA_MagicBullet::ResolveStatEffect() const
{
	return UNF_GEManagerSubsystem::FindEffect(GetAvatarActorFromActorInfo(), &UNF_SkillGEDataAsset::MagicBulletEffectClass);
}
