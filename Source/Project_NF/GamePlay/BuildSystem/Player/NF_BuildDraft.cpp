#include "GamePlay/BuildSystem/Player/NF_BuildDraft.h"

#include "GamePlay/BuildSystem/Data/NF_BuildRulesDataAsset.h"

void FNF_BuildDraft::Reset()
{
	Selections.Reset();
	PickedItemIds.Reset();
	PendingSkill = NAME_None;
}

void FNF_BuildDraft::BeginFromBuild(const TArray<FNF_BuildSelection>& CurrentBuild)
{
	Reset();
	Selections = CurrentBuild;
	for (const FNF_BuildSelection& Selection : CurrentBuild)
	{
		PickedItemIds.Add(Selection.ItemId);
	}
}

void FNF_BuildDraft::Place(FName ItemId, int32 SlotIndex, TFunctionRef<bool(const FNF_BuildSelection&)> ShouldReplace)
{
	Selections.RemoveAll(ShouldReplace);
	FNF_BuildSelection& Selection = Selections.AddDefaulted_GetRef();
	Selection.ItemId = ItemId;
	Selection.SlotIndex = SlotIndex;
	PickedItemIds.Add(ItemId);
}

bool FNF_BuildDraft::Remove(FName ItemId)
{
	if (Selections.RemoveAll([ItemId](const FNF_BuildSelection& Item) { return Item.ItemId == ItemId; }) == 0)
	{
		return false;
	}
	PickedItemIds.Remove(ItemId);
	return true;
}

bool FNF_BuildDraft::Revert(FName ItemId)
{
	if (PendingSkill == ItemId)
	{
		PendingSkill = NAME_None;
		return true;
	}
	return Remove(ItemId);
}

bool FNF_BuildDraft::SelectItem(FName ItemId, const UNF_BuildRulesDataAsset* Rules, FResolveItem ResolveItemData, bool bChoosePassiveSlot)
{
	FNF_BuildItemData Data;
	if (!IsValid(Rules) || !ResolveItemData(ItemId, Data) || Rules->GetSlotCount(Data.ItemType) < 1)
	{
		return false;
	}
	PendingType = Data.ItemType;
	PendingSkill = (PendingType == ENF_ItemType::ActiveSkill || (PendingType == ENF_ItemType::PassiveSkill && bChoosePassiveSlot)) ? ItemId : NAME_None;
	if (PendingSkill.IsNone())
	{
		const int32 TargetSlotIndex = FNF_BuildItemSlots::GetDefaultSlotIndex(Data);
		if (!FNF_BuildItemSlots::CanUseSlot(Data, TargetSlotIndex) ||
		    TargetSlotIndex >= Rules->GetSlotCount(Data.ItemType))
		{
			return false;
		}
		Place(ItemId, TargetSlotIndex, [&ResolveItemData, Data, TargetSlotIndex](const FNF_BuildSelection& Selection) {
			FNF_BuildItemData Existing;
			return ResolveItemData(Selection.ItemId, Existing) && Existing.ItemType == Data.ItemType &&
			       Selection.SlotIndex == TargetSlotIndex;
		});
	}
	return true;
}

bool FNF_BuildDraft::AssignSkill(int32 SlotIndex, const UNF_BuildRulesDataAsset* Rules,
                                       FResolveItem ResolveItemData)
{
	FNF_BuildItemData Data;
	if (!IsValid(Rules) || !ResolveItemData(PendingSkill, Data) || (Data.ItemType != ENF_ItemType::ActiveSkill && Data.ItemType != ENF_ItemType::PassiveSkill) ||
	    !FNF_BuildItemSlots::CanUseSlot(Data, SlotIndex) || SlotIndex >= Rules->GetSlotCount(Data.ItemType))
	{
		return false;
	}
	Place(PendingSkill, SlotIndex, [this, &ResolveItemData, SlotIndex](const FNF_BuildSelection& Selection) {
		FNF_BuildItemData Existing;
		const bool bResolved = ResolveItemData(Selection.ItemId, Existing);
		return Selection.ItemId == PendingSkill ||
		       (bResolved && Existing.ItemType == PendingType && Selection.SlotIndex == SlotIndex);
	});
	PendingSkill = NAME_None;
	return true;
}

bool FNF_BuildDraft::RevertSlot(ENF_ItemType ItemType, int32 SlotIndex, const TArray<FNF_BuildSelection>& CurrentBuild,
                                FResolveItem ResolveItemData)
{
	auto IsInSlot = [&ResolveItemData, ItemType, SlotIndex](const FNF_BuildSelection& Selection) {
		FNF_BuildItemData Data;
		return Selection.SlotIndex == SlotIndex && ResolveItemData(Selection.ItemId, Data) && Data.ItemType == ItemType;
	};

	bool bChanged = false;
	for (int32 Index = Selections.Num() - 1; Index >= 0; --Index)
	{
		if (IsInSlot(Selections[Index]))
		{
			PickedItemIds.Remove(Selections[Index].ItemId);
			Selections.RemoveAt(Index);
			bChanged = true;
		}
	}

	if (const FNF_BuildSelection* Equipped = CurrentBuild.FindByPredicate(IsInSlot))
	{
		// 같은 아이템이 다른 칸(액티브 스킬)으로 옮겨져 있었다면 원래 칸으로 되돌린다.
		const FName EquippedId = Equipped->ItemId;
		Selections.RemoveAll(
		    [EquippedId](const FNF_BuildSelection& Selection) { return Selection.ItemId == EquippedId; });
		Selections.Add(*Equipped);
		// 되돌린 기존 장착 항목도 빌드에 들어가므로 코스트에 포함한다.
		PickedItemIds.Add(EquippedId);
		bChanged = true;
	}

	return bChanged;
}
