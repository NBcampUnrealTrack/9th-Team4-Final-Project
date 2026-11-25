#include "GamePlay/BuildSystem/Core/NF_BuildTypesInterface.h"

bool INF_BuildItemSource::GetBuildItemData_Implementation(FNF_BuildItemData& OutData) const
{
	OutData = FNF_BuildItemData();
	return false;
}

FName FNF_BuildItemInfo::GetItemId(const UObject* Source)
{
	const INF_BuildItemSource* ItemSource = Cast<INF_BuildItemSource>(Source);
	if (!IsValid(Source) || !ItemSource)
	{
		return NAME_None;
	}
	const FNF_BuildItemIdentity* Identity = ItemSource->GetBuildIdentity();
	return Identity ? Identity->ItemId : NAME_None;
}

FText FNF_BuildItemInfo::GetDisplayName(const UObject* Source)
{
	const INF_BuildItemSource* ItemSource = Cast<INF_BuildItemSource>(Source);
	if (!IsValid(Source) || !ItemSource)
	{
		return FText::GetEmpty();
	}
	const FNF_BuildItemIdentity* Identity = ItemSource->GetBuildIdentity();
	return Identity && !Identity->DisplayName.IsEmpty() ? Identity->DisplayName : FText::FromName(GetItemId(Source));
}

int32 FNF_BuildItemSlots::GetDefaultSlotIndex(const FNF_BuildItemData& Data)
{
	if (Data.ItemType != ENF_ItemType::Armor)
	{
		return 0;
	}
	switch (Data.ArmorSlot)
	{
	case ENF_ArmorSlot::HeadArmor: return 0;
	case ENF_ArmorSlot::BodyArmor: return 1;
	case ENF_ArmorSlot::LegArmor: return 2;
	default: return INDEX_NONE;
	}
}

bool FNF_BuildItemSlots::CanUseSlot(const FNF_BuildItemData& Data, int32 SlotIndex)
{
	if (Data.ItemType == ENF_ItemType::ActiveSkill) return SlotIndex >= 0 && SlotIndex < 3;
	if (Data.ItemType == ENF_ItemType::PassiveSkill) return SlotIndex >= 0 && SlotIndex < 2;
	return SlotIndex >= 0 && SlotIndex == GetDefaultSlotIndex(Data);
}
