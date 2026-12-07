// Fill out your copyright notice in the Description page of Project Settings.


#include "NF_SkillsViewModel.h"

#include "Common/Data/Enum/NF_ItemTypes.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
#include "GamePlay/BuildSystem/Data/DataAsset/NF_BuildRulesDataAsset.h"
#include "GamePlay/Skill/NFGA_SkillBase.h"

void UNF_SkillsViewModel::Configure(
	FName InItemId, 
	const FText& InDisplayName, 
	const FNF_BuildItemData& ItemData,
	UTexture2D* InIcon,
	const FText& InDescription,
	float InCooldownSeconds)
{
	if (InItemId.IsNone()) return;


	if (ItemData.ItemType != ENF_ItemType::ActiveSkill && ItemData.ItemType != ENF_ItemType::PassiveSkill) return;

	UE_MVVM_SET_PROPERTY_VALUE(SkillId, InItemId);
	UE_MVVM_SET_PROPERTY_VALUE(DisplayName, InDisplayName);
	UE_MVVM_SET_PROPERTY_VALUE(Cost, ItemData.Cost);
	UE_MVVM_SET_PROPERTY_VALUE(Icon, InIcon);
	UE_MVVM_SET_PROPERTY_VALUE(Description, InDescription);
	UE_MVVM_SET_PROPERTY_VALUE(CooldownSeconds,FMath::Max(0.0f, InCooldownSeconds));
	UE_MVVM_SET_PROPERTY_VALUE(CastTime, ResolveSkillCastTime(ItemData));
}

float UNF_SkillsViewModel::ResolveSkillCastTime(const FNF_BuildItemData& ItemData) const
{
	if (!ItemData.AbilityClass) { return 0.0f; }

	const UNFGA_SkillBase* SkillDefaults =Cast<UNFGA_SkillBase>(ItemData.AbilityClass->GetDefaultObject());

	if (!IsValid(SkillDefaults)) {return 0.0f;}
		
	return SkillDefaults->GetCastTime();
	
}
