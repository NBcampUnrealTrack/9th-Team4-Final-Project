#include "GamePlay/BuildSystem/UI/NF_BuildShopTabWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"

void UNF_BuildShopTabWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (IsDesignTime())
	{
		bSelected = bPreviewSelected;
	}
	if (Text_Label)
	{
		Text_Label->SetText(Label);
	}
	ApplyVisuals();
}

void UNF_BuildShopTabWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (Button_Tab)
	{
		Button_Tab->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
	}
}

void UNF_BuildShopTabWidget::Setup(int32 InTabIndex, FOnTabSelected InOnTabSelected)
{
	TabIndex = InTabIndex;
	OnTabSelected = MoveTemp(InOnTabSelected);
}

void UNF_BuildShopTabWidget::SetSelected(bool bInSelected)
{
	const bool bChanged = bSelected != bInSelected;
	bSelected = bInSelected;
	ApplyVisuals();
	if (bChanged)
	{
		OnSelectedChanged(bSelected);
	}
}

void UNF_BuildShopTabWidget::SetLabel(const FText& InLabel)
{
	Label = InLabel;
	if (Text_Label)
	{
		Text_Label->SetText(Label);
	}
}

void UNF_BuildShopTabWidget::HandleClicked()
{
	OnTabSelected.ExecuteIfBound(TabIndex);
}

void UNF_BuildShopTabWidget::ApplyVisuals()
{
	if (Button_Tab)
	{
		if (bUseStateStyles)
		{
			Button_Tab->SetStyle(bSelected ? SelectedStyle : IdleStyle);
		}
		Button_Tab->SetBackgroundColor(bSelected ? SelectedColor : IdleColor);
	}
	if (Text_Label)
	{
		Text_Label->SetColorAndOpacity(FSlateColor(bSelected ? LabelSelectedColor : LabelIdleColor));
	}
}
