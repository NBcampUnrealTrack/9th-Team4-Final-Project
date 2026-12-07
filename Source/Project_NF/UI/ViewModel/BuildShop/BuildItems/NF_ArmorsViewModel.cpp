#include "NF_ArmorsViewModel.h"

#include "Common/Data/Enum/NF_ItemTypes.h"

#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
#include "GamePlay/BuildSystem/Data/DataAsset/NF_BuildRulesDataAsset.h"
	
void UNF_ArmorsViewModel::Configure(
	FName InItemId, 
	const FText& InDisplayName, 
	const FNF_BuildItemData& ItemData,
	UTexture2D* InIcon,
	const FText& InDescription,
	const FText& InEquipSlotText,
	float InDefenceBonus)
{
	if (InItemId.IsNone()) return;
	if (ItemData.ItemType != ENF_ItemType::Armor) return;
	
	UE_MVVM_SET_PROPERTY_VALUE(ItemId, InItemId);
	UE_MVVM_SET_PROPERTY_VALUE(DisplayName, InDisplayName);
	UE_MVVM_SET_PROPERTY_VALUE(Cost, ItemData.Cost);
	UE_MVVM_SET_PROPERTY_VALUE(Icon, InIcon);
	UE_MVVM_SET_PROPERTY_VALUE(Description, InDescription);

	UE_MVVM_SET_PROPERTY_VALUE(EquipSlotText,InEquipSlotText);

	UE_MVVM_SET_PROPERTY_VALUE(DefenceBonus,FMath::Max(0.0f, InDefenceBonus));
}
