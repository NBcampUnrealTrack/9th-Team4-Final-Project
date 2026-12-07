#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_KeyPromptWidget.generated.h"

class UInputAction;
class UTextBlock;
class UEnhancedInputLocalPlayerSubsystem;

// 키캡 위에 InputAction에 현재 매핑된 키를 표시하는 팝업 위젯 (상호작용/재장전 등)
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_KeyPromptWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TXT_Key;

	// 표시할 키를 조회할 입력 액션. WBP Class Defaults에서 지정한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|KeyPrompt")
	TObjectPtr<const UInputAction> InputAction;

private:
	// 키 변경(옵션) 또는 IMC 등록 시 Enhanced Input이 매핑을 다시 만들면 호출된다.
	UFUNCTION()
	void HandleControlMappingsRebuilt();

	void RefreshKeyText();

	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> BoundEnhancedInput;
};
