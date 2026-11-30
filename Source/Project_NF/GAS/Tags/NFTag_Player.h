#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

namespace NFTag_Player
{
	// @Owner: 명현 | 2026-10-13 (삭제 예정)
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Character_Ability_Death);

	// @Owner: 명현 | 2026-10-14
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Ability_Death);
	// @Owner: 명현 | 2026-11-06
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Ability_Fire);
	// @Owner: 명현 | 2026-11-06
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Ability_Zoom);
	// @Owner: 명현 | 2026-11-06
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Ability_Reload);
	
	// @Owner: 명현 | 2026-10-19
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_State_Traversal);
	
	// @Owner: 명현 | 2026-10-21
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Event_HitCheck);
	// @Owner: 명현 | 2026-10-22
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Event_HitCheckEnd);
	// @Owner: 명현 | 2026-10-22
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Event_Destroy);
	// @Owner: 명현 | 2026-10-23
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Event_DamagedCheck);
	// @Owner: 명현 | 2026-11-05
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Event_HitReact);
	// @Owner: 명현 | 2026-11-11
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Event_HitStop);
	
	// @Owner: 명현 | 2026-10-21
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_State_Death);
	
	// @Owner: 명현 | 2026-10-21
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_State_Attack);
	
	// @Owner: 명현 | 2026-11-13
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_State_MeleeAttack);
	
	// @Owner: 명현 | 2026-11-17
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_State_DownedDeath);
	
	// @Owner: 용준 | 2026-10-21
    PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_State_Reload);
	
	// @Owner: 명현 | 2026-10-30
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Data_ShieldRecoveryAmount);
	
	// @Owner: 명현 | 2026-10-30
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Data_ShieldRecoveryBlockedDuration);
	
	// @Owner: 명현 | 2026-10-30
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_State_ShieldRecoveryBlocked);
	
	// @Owner: 명현 | 2026-11-02
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_InComingEXP);
	
	// @Owner: 명현 | 2026-11-05
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);
	
	// @Owner: 명현 | 2026-11-11
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Player_HitVFX);
	
	// @Owner: 명현 | 2026-11-20
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Player_HitStopVFX);
	
	// @Owner: 명현 | 2026-11-17
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Player_HitReactSound);
	
	// @Owner: 명현 | 2026-11-26
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Player_HitReact);
	
	// @Owner: 명현 | 2026-11-17
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Player_LowHealth);
	
	// @Owner: 명현 | 2026-11-28
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Player_LevelUp);
	
	// @Owner: 명현 | 2026-11-17
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Slayer_Equip);
	
	// @Owner: 명현 | 2026-11-17
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Slayer_UnEquip);
	
	// @Owner: 지우 | 2026-11-11
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Interaction_Active);
	
	// @Owner: 명현 | 2026-11-15
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Snipe_ZoomIn);
	
	// @Owner: 명현 | 2026-11-16
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_State_Invincible);
	
	// @Owner: 명현 | 2026-11-18
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(ComboWindow_Open);
	
	// @Owner: 명현 | 2026-11-18
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Event_ComboInput);
	
	// @Owner: 명현 | 2026-11-19
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_State_SlayerMode);
	
	// @Owner: 명현 | 2026-11-19
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SlayerMode_LastAttack);
	
	// @Owner: 명현 | 2026-11-21
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_State_SlayerAttack);
	
	// @Owner: 명현 | 2026-11-29
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_State_TeamBase);
	
	// @owner : 민웅 | 2026-11-30
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_CombatRevealed);

	// @owner : 민웅 | 2026-11-30
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_CombatRevealDuration);
};
