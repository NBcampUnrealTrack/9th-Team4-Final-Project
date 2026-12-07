#include "NFGA_MagicBullet.h"

#include "Common/GAS/GEManager/Data/NF_SkillGEDataAsset.h"
#include "Common/GAS/GEManager/NF_GEManagerSubsystem.h"
#include "GameplayEffect.h"
#include "Common/GAS/Tags/NFTag_Skill.h"

UNFGA_MagicBullet::UNFGA_MagicBullet()
{
	GetMutableSkillDefaults().BuildCost = 3;
	MagnitudeTag = NFTag_Skill::Data_Weapon_LastRoundMultiplier;
}

TSubclassOf<UGameplayEffect> UNFGA_MagicBullet::ResolveStatEffect() const
{
	return StatEffectClass ? StatEffectClass : UNF_GEManagerSubsystem::FindEffect(
		GetAvatarActorFromActorInfo(), &UNF_SkillGEDataAsset::MagicBulletEffectClass);
}
