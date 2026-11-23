#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FieldNotificationId.h"
#include "NF_BuildActiveSlotSelectWidget.generated.h"

class UImage;
class UTextBlock;
class UNF_BuildShopViewModel;

// @Owner: 황준현 | 2026-11-19. 액티브 스킬을 넣을 칸(1/2)을 고르는 팝업(WBP_ActiveSlotSelect의 부모).
// 각 칸 버튼 안에 지금 그 칸에 들어 있는 액티브 스킬 아이콘을 보여 준다(오른쪽 "현재 장착"과 같은 데이터).
// 디자이너에 아래 이름으로 위젯을 두면 채운다. 모두 선택 사항.
//  Image_Slot1Icon, Image_Slot2Icon(UImage), Text_Slot1Name, Text_Slot2Name(UTextBlock)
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
	TObjectPtr<UTextBlock> Text_Slot1Name;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Slot2Name;

private:
	void Refresh();
	void UnbindViewModel();

	UPROPERTY(Transient)
	TObjectPtr<UNF_BuildShopViewModel> ViewModel;
};
