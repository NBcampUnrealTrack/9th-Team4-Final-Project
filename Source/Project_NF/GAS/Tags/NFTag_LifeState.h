#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

namespace NFTag_LifeState
{
	// @Owner: 지우 | 2026-10-16
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Life_Downed);
	
	// @Owner: 지우 | 2026-10-16
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Life_Dead);
	
	// @Owner: 지우 | 2026-10-22
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Life_Downed);
	
	// @Owner: 지우 | 2026-10-28
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Life_Revive);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Life_ReviveHealth);
	
	// @Owner: 지우 | 2026-11-10
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Life_Revive);
}