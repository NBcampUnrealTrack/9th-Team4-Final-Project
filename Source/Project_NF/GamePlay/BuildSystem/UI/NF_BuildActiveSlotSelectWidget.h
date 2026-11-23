#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FieldNotificationId.h"
#include "NF_BuildActiveSlotSelectWidget.generated.h"

class UImage;
class UTextBlock;
class UNF_BuildShopViewModel;

// @Owner: 황준현 | 2026-11-19. 액티브 스킬을 넣을 칸(1/2/3)을 고르는 팝업(WBP_ActiveSlotSelect의 부모).
// 3번째 칸(이름에 Slot3이 들어간 위젯 묶음)은 해금 전에는 숨긴다.
// 각 칸 버튼 안에 지금 그 칸에 들어 있는 액티브 스킬 아이콘을 보여 준다(오른쪽 "현재 장착"과 같은 데이터).
// 디자이너에 아래 이름으로 위젯을 두면 채운다. 모두 선택 사항.
//  Image_Slot1Icon, Image_Slot2Icon, Image_Slot3Icon(UImage), Text_Slot1Name, Text_Slot2Name, Text_Slot3Name(UTextBlock)
UCLASS()
class PROJECT_NF_API UNF_BuildActiveSlotSelectWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetShopViewModel(UNF_BuildShopViewModel* InViewModel);

protected:
	virtual void NativeDestruct() override;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Image_Slot1Icon;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Image_Slot2Icon;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Image_Slot3Icon;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Slot1Name;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Slot2Name;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Slot3Name;

	// 안내 문구. 3번째 칸 해금 여부에 따라 아래 두 문구 중 하나를 쓴다.
	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Prompt;

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FText PromptTwoSlots = FText::FromString(TEXT("배치할 슬롯을 선택하세요 ( 1 or 2 )"));

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FText PromptThreeSlots = FText::FromString(TEXT("배치할 슬롯을 선택하세요 ( 1, 2 or 3 )"));

private:
	void Refresh();
	// 3번째 칸 묶음(Image_Slot3Icon을 감싼 위젯 중 이름에 Slot3이 들어간 가장 바깥 위젯).
	UWidget* FindSlot3Root() const;
	void UnbindViewModel();

	UPROPERTY(Transient)
	TObjectPtr<UNF_BuildShopViewModel> ViewModel;
};
