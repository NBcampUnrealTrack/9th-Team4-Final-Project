#include "UI/Widget/Status/NF_BuffIconWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

void UNF_BuffIconWidget::SetBuffStatus(UTexture2D* Icon, const FNF_BuffStatusEntry& Status)
{
	CurrentStatus = Status;

	if (IsValid(IMG_Icon.Get()))
	{
		// WBP에서 정한 아이콘 크기를 유지한다.
		IMG_Icon->SetBrushFromTexture(Icon, false);
	}

	if (IsValid(TXT_Stack.Get()))
	{
		const bool bShowStack = Status.StackCount > 1;
		TXT_Stack->SetVisibility(bShowStack ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bShowStack)
		{
			TXT_Stack->SetText(FText::AsNumber(Status.StackCount));
		}
	}
}
