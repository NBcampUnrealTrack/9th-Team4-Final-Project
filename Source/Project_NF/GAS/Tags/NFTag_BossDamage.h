#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/**
 * Keys into FNF_BossCombatDataRow::PatternDamage. One tag per damage source (not per pattern), so a pattern
 * that deals several kinds of damage can expose several tags. New bosses may add tags under Boss.Damage
 * here or in Config/Tags without touching the row struct.
 */
namespace NFTag_BossDamage
{
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Root);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(AreaVolley);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(ThreatVolley);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GroundDamageZone);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HomingVolley);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(CenterBlast);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(LineStrike);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(LastGasp);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(RadialSlam_Circle);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(RadialSlam_Line);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(BurrowBomber_Bomb);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SpinLineStrike_Line);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(BurstCombo_Front);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(BurstCombo_Center);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SlamBurst_Projectile);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GravityWell_Explosion);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FanVolley_Projectile);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SummonRange_Projectile);
}
