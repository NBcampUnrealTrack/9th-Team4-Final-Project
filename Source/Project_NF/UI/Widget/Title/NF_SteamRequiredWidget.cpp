#include "UI/Widget/Title/NF_SteamRequiredWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"

void UNF_SteamRequiredWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (Btn_QuitGame) Btn_QuitGame->OnClicked.AddDynamic(this, &ThisClass::HandleQuitClicked);
	SetIsFocusable(true);
}

void UNF_SteamRequiredWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// 키보드로도 바로 종료할 수 있게 포커스를 가져온다.
	if (Btn_QuitGame)
	{
		Btn_QuitGame->SetKeyboardFocus();
	}
	else
	{
		SetKeyboardFocus();
	}
}

FReply UNF_SteamRequiredWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Enter || Key == EKeys::Escape || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		HandleQuitClicked();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UNF_SteamRequiredWidget::SetMessage(const FText& Message)
{
	if (Text_Message && !Message.IsEmpty())
	{
		Text_Message->SetText(Message);
	}
}

void UNF_SteamRequiredWidget::HandleQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
