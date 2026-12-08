#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_SteamRequiredWidget.generated.h"

class UButton;
class UTextBlock;

/**
 * 타이틀에서 Steam 연동이 안 되어 있을 때 띄우는 안내 창(WBP_SteamRequired의 부모).
 * 확인(종료) 버튼이나 Enter/Esc를 누르면 게임을 종료한다. 이 창은 닫기만 하고 계속할 수 없다.
 */
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_SteamRequiredWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 안내 문구를 바꾼다(버전 불일치 안내 등 다른 종료 안내에 같은 창을 쓸 때). 비어 있으면 WBP 문구를 그대로 둔다. */
	void SetMessage(const FText& Message);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** 누르면 게임을 종료한다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> Btn_QuitGame;

	/** 안내 문구. WBP에 적힌 문구를 그대로 쓴다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Message;

private:
	UFUNCTION()
	void HandleQuitClicked();
};
