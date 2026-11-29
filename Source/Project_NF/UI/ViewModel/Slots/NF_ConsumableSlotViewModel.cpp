
#include "NF_ConsumableSlotViewModel.h"

#include "GamePlay/ConsumableItems/NF_ConsumableComponent.h"
#include "GamePlay/ConsumableItems/Data/NF_ConsumableItemDataAsset.h"

void UNF_ConsumableSlotViewModel::OnInitializeViewModel()
{
	OnViewModelContextChanged();
}

void UNF_ConsumableSlotViewModel::OnViewModelContextChanged()
{
	UNF_ConsumableComponent* NewComponent = nullptr;

	if (APawn* Pawn = GetViewModelContext().Pawn.Get())
	{
		NewComponent = Pawn->FindComponentByClass<UNF_ConsumableComponent>();
	}

	BindConsumableComponent(NewComponent);
}

void UNF_ConsumableSlotViewModel::OnDeinitializeViewModel()
{
	BindConsumableComponent(nullptr);
}

void UNF_ConsumableSlotViewModel::BindConsumableComponent(UNF_ConsumableComponent* NewComponent)
{
	if (ConsumableComponent.Get() != NewComponent)
	{
		if (UNF_ConsumableComponent* Previous = ConsumableComponent.Get())
		{
			Previous->OnSlotsChanged.RemoveDynamic(this, &UNF_ConsumableSlotViewModel::RefreshSlot);
		}

		ConsumableComponent = NewComponent;

		if (NewComponent)
		{
			NewComponent->OnSlotsChanged.AddDynamic(this, &UNF_ConsumableSlotViewModel::RefreshSlot);
		}
	}

	RefreshSlot();
}

void UNF_ConsumableSlotViewModel::RefreshSlot()
{
	constexpr int32 PotionSlotIndex = 0;

	FNF_ConsumableSlotViewData ViewData;
	FNF_ConsumableSlot Slot;

	UNF_ConsumableComponent* Component = ConsumableComponent.Get();
	if (Component && Component->GetSlot(PotionSlotIndex, Slot) && Slot.ItemData)
	{
		ViewData.ItemId = Slot.ItemData->ItemId;
		ViewData.DisplayName = Slot.ItemData->DisplayName;
		ViewData.Icon = Slot.ItemData->GetItemIcon();
		ViewData.Quantity = Slot.Quantity;
	}

	UpdateSlot(ViewData);
}

void UNF_ConsumableSlotViewModel::UpdateSlot(const FNF_ConsumableSlotViewData& NewData)
{
	const int32 NewQuantity = FMath::Max(0, NewData.Quantity);

	bool bNewCanUse = false;

	if (!NewData.ItemId.IsNone() && NewQuantity > 0)
	{
		bNewCanUse = NewData.bUsageAllowed;
	}

	UE_MVVM_SET_PROPERTY_VALUE(SelectedItemId, NewData.ItemId);
	UE_MVVM_SET_PROPERTY_VALUE(SelectedItemName, NewData.DisplayName);
	UE_MVVM_SET_PROPERTY_VALUE(SelectedItemIcon, NewData.Icon);
	UE_MVVM_SET_PROPERTY_VALUE(Quantity, NewQuantity);
	UE_MVVM_SET_PROPERTY_VALUE(ShortcutText, NewData.ShortcutText);
	UE_MVVM_SET_PROPERTY_VALUE(bCanUse, bNewCanUse);
}
