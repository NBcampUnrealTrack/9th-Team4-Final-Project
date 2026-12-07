#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

namespace NFGameplayCueTags
{
	//2026-10-13 강명우
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_Telegraph);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_ProjectileImpact);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_ThreatVolley_Impact);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_CenterBlast_Impact);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_TargetWarning);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_Submerge);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_Emerge);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_Relocate_Landing);
	// 강명우 10-29
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_GroundDamageZone_Start);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_GroundDamageZone_End);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_AreaVolley_Launch);
	// Server -> all clients sound: SourceObject = USoundBase (UNF_SoundLibrary::PlaySoundForAll -> GC_Sound)
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Sound);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_BurrowBomber_Impact);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_BurrowBomber_Emerge);
	// RadialSlam sounds: SourceObject = USoundBase (played by UNFGC_Sound children GC_Boss_RadialSlam_*)
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_RadialSlam_Windup);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_RadialSlam_Impact);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_RadialSlam_Line);
	// SpinLineStrike sounds: SourceObject = USoundBase (played by UNFGC_Sound children GC_Boss_SpinLineStrike_*)
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_SpinLineStrike_Windup);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_SpinLineStrike_Impact);
	// BurstCombo sounds: played by UNFGC_Sound children GC_Boss_BurstCombo_* (Play Cue Sound)
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_BurstCombo_Warning);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_BurstCombo_Hit);
	// ThreatVolley fire sound (impact sound uses GameplayCue_Boss_ThreatVolley_Impact)
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_ThreatVolley_Fire);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_ThreatVolley_Roar);
	// GroundDamageZone montage sounds: played by UNFGC_Sound children GC_Boss_GroundDamageZone_Warning/_Cast
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_GroundDamageZone_Warning);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_GroundDamageZone_Cast);
	// LineStrike / HomingVolley sounds: played by UNFGC_Sound children (Play Cue Sound)
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_LineStrike_Warning);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_LineStrike_Strike);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_HomingVolley_Launch);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_HomingVolley_Explode);

	// FanVolley / GravityWell / SlamBurst sounds: played by UNFGC_Sound children (Play Cue Sound)
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_FanVolley_Warning);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_FanVolley_Fire);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_GravityWell_Fire);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_GravityWell_WellStart);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_GravityWell_Explode);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_SlamBurst_Warning);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_SlamBurst_Impact);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_SlamBurst_Return);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_SummonRange_Summon);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_SummonRange_Fire);
	
	// @Owner: 용준 | 2026-10-29
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Weapon_Fire);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Weapon_ProjectileHit);
	
	// @Owner: 용준 | 2026-11-13
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Weapon_Reload);
	
	// @Owner: 지우 | 2026-11-17
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Reward_KeyHolder);
	
	// @Owner: 경환 | 2026-11-19
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Monster_Attack_Impact);

	// @Owner: 경환 | 2026-11-20
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Monster_Attack_Landing);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Monster_Attack_Muzzle);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Monster_Attack_WallImpact);
}
