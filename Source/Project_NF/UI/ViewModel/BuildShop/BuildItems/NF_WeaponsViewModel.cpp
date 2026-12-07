#include "NF_WeaponsViewModel.h"

#include "Common/Data/Enum/NF_ItemTypes.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
#include "GamePlay/BuildSystem/Data/DataAsset/NF_BuildRulesDataAsset.h"
#include "GamePlay/Weapons/Data/NF_WeaponDataAsset.h"

void UNF_WeaponsViewModel::Configure(
	FName InItemId, 
	const FText& InDisplayName, 
	const FNF_BuildItemData& ItemData,
	const UNF_WeaponDataAsset* WeaponData,
	UTexture2D* InIcon,
	const FText& InDescription)
{
	if (InItemId.IsNone()) return;
	if (ItemData.ItemType != ENF_ItemType::Weapon) return;
	if (!IsValid(WeaponData))return;

	UE_MVVM_SET_PROPERTY_VALUE(ItemId, InItemId);
	UE_MVVM_SET_PROPERTY_VALUE(DisplayName, InDisplayName);
	UE_MVVM_SET_PROPERTY_VALUE(Cost, ItemData.Cost);
	UE_MVVM_SET_PROPERTY_VALUE(Icon, InIcon);
	UE_MVVM_SET_PROPERTY_VALUE(Description, InDescription);

	UE_MVVM_SET_PROPERTY_VALUE(Damage, WeaponData->Damage);
	UE_MVVM_SET_PROPERTY_VALUE(RoundsPerMinute,WeaponData->RoundsPerMinute);
	UE_MVVM_SET_PROPERTY_VALUE(MagazineSize,WeaponData->MagazineSize);
	
	UE_MVVM_SET_PROPERTY_VALUE(FireModeText,GetFireModeText(WeaponData->FireMode));
}

FText UNF_WeaponsViewModel::GetFireModeText(ENF_FireMode FireMode) const
{

	if (FireMode == ENF_FireMode::Automatic)
	{
		 return NSLOCTEXT("NFBuildUI", "Automatic", "자동");
	}
	else
	{
		return NSLOCTEXT("NFBuildUI", "SemiAutomatic", "반자동");
	}
}
