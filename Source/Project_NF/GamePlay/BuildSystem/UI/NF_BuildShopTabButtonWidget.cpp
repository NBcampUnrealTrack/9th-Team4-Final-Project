#include "GamePlay/BuildSystem/UI/NF_BuildShopTabButtonWidget.h"

void UNF_BuildShopTabButtonWidget::Setup(int32 InTabIndex, FOnTabSelected InOnTabSelected)
{
	TabIndex = InTabIndex;
	OnTabSelected = MoveTemp(InOnTabSelected);
	OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
}

void UNF_BuildShopTabButtonWidget::HandleClicked()
{
	OnTabSelected.ExecuteIfBound(TabIndex);
}
