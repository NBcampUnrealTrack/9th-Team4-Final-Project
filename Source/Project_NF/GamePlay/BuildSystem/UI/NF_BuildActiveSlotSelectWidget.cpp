#include "GamePlay/BuildSystem/UI/NF_BuildActiveSlotSelectWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/PanelWidget.h"
#include "UI/Data/NF_BuildShopSlotViewData.h"
#include "UI/ViewModel/BuildShop/NF_BuildShopViewModel.h"

void UNF_BuildActiveSlotSelectWidget::SetShopViewModel(UNF_BuildShopViewModel* InViewModel)
{
	if (ViewModel == InViewModel) return;

	UnbindViewModel();
	ViewModel = InViewModel;
	if (IsValid(ViewModel))
	{
		const UE::FieldNotification::FFieldId Field = ViewModel->GetFieldNotificationDescriptor().GetField(
			ViewModel->GetClass(), TEXT("LoadoutSlots"));
		if (Field.IsValid())
		{
			ViewModel->AddFieldValueChangedDelegate(Field,
				INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateWeakLambda(this,
					[this](UObject*, UE::FieldNotification::FFieldId) { Refresh(); }));
		}
	}
	Refresh();
}

void UNF_BuildActiveSlotSelectWidget::NativeDestruct()
{
	UnbindViewModel();
	Super::NativeDestruct();
}

void UNF_BuildActiveSlotSelectWidget::UnbindViewModel()
{
	if (IsValid(ViewModel))
	{
		ViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
	ViewModel = nullptr;
}

UWidget* UNF_BuildActiveSlotSelectWidget::FindSlot3Root() const
{
	UWidget* Root = Image_Slot3Icon;
	for (UWidget* Up = Root ? Root->GetParent() : nullptr; Up; Up = Up->GetParent())
	{
		if (Up->GetName().Contains(TEXT("Slot3"))) Root = Up;
	}
	return Root;
}

void UNF_BuildActiveSlotSelectWidget::Refresh()
{
	
	UImage* const Icons[] = {Image_Slot1Icon, Image_Slot2Icon, Image_Slot3Icon};
	UTextBlock* const Names[] = {Text_Slot1Name, Text_Slot2Name, Text_Slot3Name};

	// 3번째 칸은 해금됐을 때만 보인다.
	const bool bSlot3Unlocked = IsValid(ViewModel) && ViewModel->GetLoadoutSlots().ContainsByPredicate(
		[](const FNF_BuildShopSlotViewData& Data)
		{
			return Data.ItemType == ENF_ItemType::ActiveSkill && Data.SlotIndex == 2 && Data.bIsUnlocked;
		});
	if (UWidget* Slot3Root = FindSlot3Root())
	{
		Slot3Root->SetVisibility(bSlot3Unlocked ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (Text_Prompt)
	{
		Text_Prompt->SetText(bSlot3Unlocked && Image_Slot3Icon ? PromptThreeSlots : PromptTwoSlots);
	}
	
	for (int32 SlotIndex = 0; SlotIndex < UE_ARRAY_COUNT(Icons); ++SlotIndex)
	{
		// 오른쪽 "현재 장착"의 액티브 1/2 칸과 같은 항목(이번에 편집 중인 빌드 기준).
		const FNF_BuildShopSlotViewData* SlotData = nullptr;
		if (IsValid(ViewModel))
		{
			SlotData = ViewModel->GetLoadoutSlots().FindByPredicate([SlotIndex](const FNF_BuildShopSlotViewData& Data)
			{
				return Data.ItemType == ENF_ItemType::ActiveSkill && Data.SlotIndex == SlotIndex;
			});
		}
		const bool bHasItem = SlotData && !SlotData->ItemId.IsNone();

		if (UImage* Icon = Icons[SlotIndex])
		{
			if (bHasItem && SlotData->Icon)
			{
				Icon->SetBrushFromTexture(SlotData->Icon);
				Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
			else
			{
				Icon->SetVisibility(ESlateVisibility::Hidden);
			}
		}
		if (UTextBlock* Name = Names[SlotIndex])
		{
			Name->SetText(bHasItem ? SlotData->ItemName : FText::GetEmpty());
		}
	}
}
