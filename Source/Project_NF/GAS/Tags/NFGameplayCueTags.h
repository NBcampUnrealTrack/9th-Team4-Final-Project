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
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Boss_BurrowBomber_Impact);
	
	// @Owner: 용준 | 2026-10-29
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Weapon_Fire);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Weapon_ProjectileHit);
	
	// @Owner: 용준 | 2026-11-13
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Weapon_Reload);
	
	// @Owner: 지우 | 2026-11-17
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Reward_KeyHolder);
}
