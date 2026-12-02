#include "UI/Widget/NF_KeyPromptWidget.h"

#include "Components/TextBlock.h"
#include "Core/Input/NF_KeyBindingSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"

void UNF_KeyPromptWidget::NativeConstruct()
{
	Super::NativeConstruct();

	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	UEnhancedInputLocalPlayerSubsystem* EnhancedInput = IsValid(LocalPlayer) ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (BoundEnhancedInput.Get() != EnhancedInput)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Previous = BoundEnhancedInput.Get())
		{
			Previous->ControlMappingsRebuiltDelegate.RemoveDynamic(this, &ThisClass::HandleControlMappingsRebuilt);
		}
		BoundEnhancedInput = EnhancedInput;
		if (IsValid(EnhancedInput))
		{
			EnhancedInput->ControlMappingsRebuiltDelegate.AddUniqueDynamic(this, &ThisClass::HandleControlMappingsRebuilt);
		}
	}

	RefreshKeyText();
}

void UNF_KeyPromptWidget::NativeDestruct()
{
	if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = BoundEnhancedInput.Get())
	{
		EnhancedInput->ControlMappingsRebuiltDelegate.RemoveDynamic(this, &ThisClass::HandleControlMappingsRebuilt);
	}
	BoundEnhancedInput.Reset();

	Super::NativeDestruct();
}

void UNF_KeyPromptWidget::HandleControlMappingsRebuilt()
{
	RefreshKeyText();
}

void UNF_KeyPromptWidget::RefreshKeyText()
{
	if (!IsValid(TXT_Key)) return;

	const UEnhancedInputLocalPlayerSubsystem* EnhancedInput = BoundEnhancedInput.Get();
	if (!IsValid(EnhancedInput) || !IsValid(InputAction))
	{
		// 조회할 수 없으면 디자이너에 입력된 기본 글자를 유지한다.
		return;
	}

	// 키보드/마우스 키를 우선 표시한다.
	FKey DisplayKey;
	for (const FKey& Key : EnhancedInput->QueryKeysMappedToAction(InputAction))
	{
		if (!Key.IsValid() || Key.IsGamepadKey() || Key.IsTouch()) continue;
		DisplayKey = Key;
		break;
	}

	if (DisplayKey.IsValid())
	{
		TXT_Key->SetText(UNF_KeyBindingSubsystem::GetKeyDisplayText(DisplayKey));
	}
}
