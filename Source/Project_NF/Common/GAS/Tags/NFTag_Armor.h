#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

namespace NFTag_Armor
{
	// @Owner: 용준 | 2026-10-21
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Armor_BaseDefence);
	
	// @Owner: 용준 | 2026-11-09
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Armor_AdditionalDefence_Head);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Armor_AdditionalDefence_Body);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Armor_AdditionalDefence_Leg);

	// @Owner: 용준 | 2026-11-09
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Hit_Region_Head);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Hit_Region_Body);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Hit_Region_Leg);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Hit_Region_Unknown);
}
