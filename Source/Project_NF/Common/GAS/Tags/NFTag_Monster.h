#pragma once

#include "NativeGameplayTags.h"

namespace NFTag_Monster
{
	// @Owner: 경환 | 2026-11-18
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Monster_LightningRoar);
	//@Owner: 경환 | 2026-10-12
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Monster_Dead);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Monster_Attacking);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Monster_HitReact);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Monster_Stunned);
	
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Monster_BasicAttack);
	
	// @Owner: 경환 | 2026-10-14
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Monster_Damage);
	
	// @Owner: 경환 | 2026-10-15
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Monster_RangedAttack);

	// @Owner: 경환 | 2026-11-10
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Monster_RangedAttack_Fire);
	
	// @Owner: 경환 | 2026-10-19
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Monster_LeapAttack);
	
	// @Owner: 지우 | 2026-11-04
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Monster_Experience);

	// @Owner: 경환 | 2026-12-03
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Monster_EliteKillAttackBonus);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Monster_EliteKillDefenceBonus);
}
