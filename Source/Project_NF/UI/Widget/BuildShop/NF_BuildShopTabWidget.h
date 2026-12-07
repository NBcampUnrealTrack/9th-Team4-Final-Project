#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateTypes.h"
#include "NF_BuildShopTabWidget.generated.h"

class UButton;
class UTextBlock;

// @Owner: 황준현 | 2026-11-19. 빌드 상점 카테고리 탭 하나(WBP_BuildShopTab의 부모).
// 모양은 WBP 디자이너에서 정하고, 디자이너에 아래 이름으로 위젯을 둔다.
//  Button_Tab(UButton), Text_Label(UTextBlock)
// 상점(UNF_BuildShopScreenWidget)이 Tab_0, Tab_1 ... 이름의 인스턴스를 찾아 클릭을 연결하고 선택 상태를 바꾼다.
UCLASS(Abstract)
class PROJECT_NF_API UNF_BuildShopTabWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	DECLARE_DELEGATE_OneParam(FOnTabSelected, int32 /*TabIndex*/);

	void Setup(int32 InTabIndex, FOnTabSelected InOnTabSelected);

	UFUNCTION(BlueprintCallable, Category = "NF|Build|UI")
	void SetSelected(bool bInSelected);

	UFUNCTION(BlueprintPure, Category = "NF|Build|UI")
	bool IsSelected() const { return bSelected; }

	UFUNCTION(BlueprintCallable, Category = "NF|Build|UI")
	void SetLabel(const FText& InLabel);

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeOnInitialized() override;

	// 선택 상태가 바뀔 때 BP에서 애니메이션 등을 붙이고 싶으면 구현한다. 색은 C++이 먼저 바꾼다.
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Build|UI")
	void OnSelectedChanged(bool bInSelected);

	// 탭 글자. 상점 WBP에 놓은 인스턴스마다 디자이너에서 바꿀 수 있다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|UI", meta = (ExposeOnSpawn = "true"))
	FText Label = FText::FromString(TEXT("탭"));

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color")
	FLinearColor SelectedColor = FLinearColor(0.85f, 0.66f, 0.2f, 1.f);

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color")
	FLinearColor IdleColor = FLinearColor(0.12f, 0.12f, 0.12f, 1.f);

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color")
	FLinearColor LabelSelectedColor = FLinearColor(0.05f, 0.04f, 0.03f, 1.f);

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color")
	FLinearColor LabelIdleColor = FLinearColor(0.85f, 0.82f, 0.75f, 1.f);

	// @Owner: 황준현 | 2026-12-01. 켜면 선택 여부에 따라 버튼 스타일(텍스처)을 통째로 바꾼다. 색(SelectedColor/IdleColor)은 그 위에 곱해진다.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Style")
	bool bUseStateStyles = false;

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Style", meta = (EditCondition = "bUseStateStyles"))
	FButtonStyle IdleStyle;

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Style", meta = (EditCondition = "bUseStateStyles"))
	FButtonStyle SelectedStyle;

	// 디자이너 미리보기에서 선택된 모양으로 볼지.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI")
	bool bPreviewSelected = false;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidget))
	TObjectPtr<UButton> Button_Tab;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidget))
	TObjectPtr<UTextBlock> Text_Label;

private:
	UFUNCTION()
	void HandleClicked();

	void ApplyVisuals();

	int32 TabIndex = INDEX_NONE;
	bool bSelected = false;
	FOnTabSelected OnTabSelected;
};
