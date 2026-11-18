// NF_BuildLoadoutPanelWidget.cpp

#include "GamePlay/BuildSystem/UI/NF_BuildLoadoutPanelWidget.h"

#include "GamePlay/BuildSystem/UI/NF_BuildLoadoutSlotWidget.h"
#include "UI/ViewModel/BuildShop/NF_BuildShopViewModel.h"
#include "UI/Data/NF_BuildShopSlotViewData.h"

void UNF_BuildLoadoutPanelWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	static const TCHAR* const SlotNames[] = {
		TEXT("Slot_Weapon"), TEXT("Slot_Head"), TEXT("Slot_Top"), TEXT("Slot_Bottom"),
		TEXT("Slot_Active1"), TEXT("Slot_Active2"), TEXT("Slot_Passive")
	};
	const TArray<UNF_BuildLoadoutSlotWidget*, TInlineAllocator<7>> Slots = GetSlotWidgets();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (Slots[Index])
		{
			// 칸 클릭은 ViewModel로 바로 전달한다.
			Slots[Index]->OnClicked.AddUObject(this, &ThisClass::HandleSlotClicked);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("LoadoutPanel %s: '%s' 칸 위젯이 없습니다. NF_BuildLoadoutSlotWidget을 이 이름으로 배치하세요."),
				*GetName(), SlotNames[Index]);
		}
	}
	Refresh();
}

void UNF_BuildLoadoutPanelWidget::NativeDestruct()
{
	UnbindViewModel();
	Super::NativeDestruct();
}

TArray<UNF_BuildLoadoutSlotWidget*, TInlineAllocator<7>> UNF_BuildLoadoutPanelWidget::GetSlotWidgets() const
{
	return {
		Slot_Weapon.Get(), Slot_Head.Get(), Slot_Top.Get(), Slot_Bottom.Get(),
		Slot_Active1.Get(), Slot_Active2.Get(), Slot_Passive.Get()
	};
}

void UNF_BuildLoadoutPanelWidget::SetShopViewModel(UNF_BuildShopViewModel* InViewModel)
{
	if (ViewModel == InViewModel) return;

	UnbindViewModel();
	ViewModel = InViewModel;
	bHasShownOnce = false;

	if (IsValid(ViewModel))
	{
		const UE::FieldNotification::FFieldId Field = ViewModel->GetFieldNotificationDescriptor().GetField(
			ViewModel->GetClass(), TEXT("LoadoutSlots"));
		if (ensure(Field.IsValid()))
		{
			ViewModel->AddFieldValueChangedDelegate(Field,
				INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleLoadoutChanged));
		}
	}
	Refresh();
}

void UNF_BuildLoadoutPanelWidget::UnbindViewModel()
{
	if (IsValid(ViewModel))
	{
		ViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
	ViewModel = nullptr;
}

void UNF_BuildLoadoutPanelWidget::HandleLoadoutChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
	Refresh();
}

void UNF_BuildLoadoutPanelWidget::Refresh()
{
	static const TArray<FNF_BuildShopSlotViewData> Empty;
	const TArray<FNF_BuildShopSlotViewData>& Data = IsValid(ViewModel) ? ViewModel->GetLoadoutSlots() : Empty;

	// 상점을 처음 열었을 때는 강조하지 않고, 이후 변경분만 깜빡인다.
	const bool bAnimate = bHasShownOnce;
	const TArray<UNF_BuildLoadoutSlotWidget*, TInlineAllocator<7>> Slots = GetSlotWidgets();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (Slots[Index])
		{
			Slots[Index]->SetSlotData(Data.IsValidIndex(Index) ? Data[Index] : FNF_BuildShopSlotViewData(), bAnimate);
		}
	}
	bHasShownOnce = Data.Num() > 0;
}

void UNF_BuildLoadoutPanelWidget::HandleSlotClicked(UNF_BuildLoadoutSlotWidget* ClickedSlot)
{
	if (!IsValid(ViewModel)) return;

	const int32 Index = GetSlotWidgets().IndexOfByKey(ClickedSlot);
	if (Index != INDEX_NONE)
	{
		ViewModel->ClickLoadoutSlot(Index);
	}
}
