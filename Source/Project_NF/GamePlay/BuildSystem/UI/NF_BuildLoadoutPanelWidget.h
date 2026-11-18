// NF_BuildLoadoutPanelWidget.h

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FieldNotificationId.h"
#include "NF_BuildLoadoutPanelWidget.generated.h"

class UNF_BuildShopViewModel;
class UNF_BuildLoadoutSlotWidget;

/**
 * @Owner: 황준현 | 2026-11-10. 빌드 상점 하단의 장착 현황 패널(WBP_BuildLoadoutPanel의 부모).
 * ViewModel의 LoadoutSlots(무기/머리/상의/하의/액티브1/액티브2/패시브)를 같은 이름의 칸 위젯에 나눠 준다.
 * 배치와 모양은 WBP에서 정하고, 칸 위젯은 아래 이름으로 배치한다.
 *  Slot_Weapon, Slot_Head, Slot_Top, Slot_Bottom, Slot_Active1, Slot_Active2, Slot_Passive
 */
UCLASS(Abstract)
class PROJECT_NF_API UNF_BuildLoadoutPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetShopViewModel(UNF_BuildShopViewModel* InViewModel);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UNF_BuildLoadoutSlotWidget> Slot_Weapon;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UNF_BuildLoadoutSlotWidget> Slot_Head;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UNF_BuildLoadoutSlotWidget> Slot_Top;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UNF_BuildLoadoutSlotWidget> Slot_Bottom;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UNF_BuildLoadoutSlotWidget> Slot_Active1;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UNF_BuildLoadoutSlotWidget> Slot_Active2;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UNF_BuildLoadoutSlotWidget> Slot_Passive;

private:
	void Refresh();
	void HandleLoadoutChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
	void UnbindViewModel();
	void HandleSlotClicked(UNF_BuildLoadoutSlotWidget* ClickedSlot);

	// ViewModel LoadoutSlots와 같은 순서.
	TArray<UNF_BuildLoadoutSlotWidget*, TInlineAllocator<7>> GetSlotWidgets() const;

	UPROPERTY(Transient)
	TObjectPtr<UNF_BuildShopViewModel> ViewModel;

	bool bHasShownOnce = false;
};
