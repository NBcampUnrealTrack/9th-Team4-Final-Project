// NF_BuildItemTooltipWidget.cpp

#include "GamePlay/BuildSystem/UI/NF_BuildItemTooltipWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "UI/ViewModel/BuildShop/NF_BuildShopViewModel.h"

void UNF_BuildItemTooltipWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UNF_BuildItemTooltipWidget::SetFromCatalogItem(const FNF_BuildShopItemViewData& Item)
{
	Apply(Item.DisplayName, Item.ItemType, Item.ItemCost, Item.Icon, Item.Description, Item.StatLines);
}

bool UNF_BuildItemTooltipWidget::SetFromSlot(const FNF_BuildShopSlotViewData& SlotData)
{
	if (!SlotData.ItemId.IsNone())
	{
		Apply(SlotData.ItemName, SlotData.ItemType, SlotData.ItemCost, SlotData.Icon, SlotData.Description, SlotData.StatLines);
		return true;
	}
	if (!SlotData.EquippedItemId.IsNone())
	{
		// 해제 예정 칸: 코스트는 Draft에 없으므로 표시하지 않는다.
		Apply(SlotData.EquippedItemName, SlotData.ItemType, INDEX_NONE, SlotData.Icon, SlotData.Description, SlotData.StatLines);
		return true;
	}
	return false;
}

void UNF_BuildItemTooltipWidget::Apply(const FText& Name, ENF_ItemType ItemType, int32 Cost, UTexture2D* Icon,
	const FText& Description, const TArray<FText>& StatLines)
{
	if (Text_Name)
	{
		Text_Name->SetText(Name);
	}
	if (Text_Type)
	{
		Text_Type->SetText(GetTypeLabel(ItemType));
	}
	if (Text_Cost)
	{
		Text_Cost->SetText(Cost >= 0 ? FText::Format(CostFormat, FText::AsNumber(Cost)) : FText::GetEmpty());
		Text_Cost->SetVisibility(Cost >= 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (Text_Description)
	{
		const FText Shown = Description.IsEmpty() ? EmptyDescriptionText : Description;
		Text_Description->SetText(Shown);
		Text_Description->SetVisibility(Shown.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (Text_Stats)
	{
		TArray<FString> Lines;
		for (const FText& Line : StatLines)
		{
			Lines.Add(StatBullet + Line.ToString());
		}
		Text_Stats->SetText(FText::FromString(FString::Join(Lines, TEXT("\n"))));
		Text_Stats->SetVisibility(Lines.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (Image_Icon)
	{
		if (Icon)
		{
			Image_Icon->SetBrushFromTexture(Icon);
			Image_Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			Image_Icon->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	OnTooltipContentChanged();
}

FText UNF_BuildItemTooltipWidget::GetTypeLabel(ENF_ItemType ItemType)
{
	switch (ItemType)
	{
	case ENF_ItemType::Weapon: return FText::FromString(TEXT("무기"));
	case ENF_ItemType::Armor: return FText::FromString(TEXT("장비"));
	case ENF_ItemType::ActiveSkill: return FText::FromString(TEXT("액티브 스킬"));
	case ENF_ItemType::PassiveSkill: return FText::FromString(TEXT("패시브 스킬"));
	default: return FText::GetEmpty();
	}
}
