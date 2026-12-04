// NF_BuildLoadoutPanelWidget.h

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FieldNotificationId.h"
#include "GamePlay/Combat/Armor/NF_ArmorTypes.h"
#include "GamePlay/Combat/Weapons/NF_WeaponTypes.h"
#include "NF_BuildLoadoutPanelWidget.generated.h"

struct FNF_BuildCatalogGroupLayout;
struct FNF_BuildShopSlotViewData;
class UTexture2D;
class UNF_BuildShopViewModel;
class UNF_BuildLoadoutSlotWidget;
class UTextBlock;
class UWidget;
class UWidgetTree;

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

	// @Owner: 황준현 | 2026-12-03. 카탈로그 줄 머리글 그림(무기 종류·방어구 부위 실루엣)을 장착 칸 아이콘으로 쓴다.
	// 원본 DA를 건드리지 않고 상점 WBP의 CatalogGroupLayouts에 넣은 그림을 그대로 받아온다.
	void SetCatalogIcons(const TArray<FNF_BuildCatalogGroupLayout>& Layouts);

	// @Owner: 황준현 | 2026-11-19. 가로 한 줄(SlotsContainerName)로 놓인 칸들을 Columns열 격자로 다시 놓는다.
	// 상점 오른쪽 세로 영역에 패널을 넣을 때 쓴다.
	// 칸은 왼쪽 열에 무기·머리·상의·하의, 오른쪽 열에 액티브1·액티브2·액티브3·패시브1·패시브2로 놓인다.
	void ArrangeSlotsInGrid(int32 Columns, const FMargin& CellPadding);

	// 패널 제목(TitleWidgetName) 바로 옆에 "선택 중 코스트 / 최대 코스트"를 띄운다.
	void ShowCostNextToTitle();

	// 위 두 배치를 위젯 트리에 직접 적용한다. 런타임 트리와 WBP 디자이너 트리(굽기 도구) 양쪽에서 쓴다.
	static bool ArrangeSlotsInTree(UWidgetTree& Tree, FName ContainerName, int32 Columns,
		const FMargin& CellPadding, TArray<UWidget*>& OutNewWidgets);
	static UTextBlock* AddTitleCostInTree(UWidgetTree& Tree, FName TitleName, TArray<UWidget*>& OutNewWidgets);

	// 디자이너에 둘 코스트 글자 이름. 이 이름으로 배치하면 C++이 그 위젯에 코스트를 쓴다.
	static constexpr const TCHAR* CostTextName = TEXT("Text_Cost");

	FName GetSlotsContainerName() const { return SlotsContainerName; }
	FName GetTitleWidgetName() const { return TitleWidgetName; }

protected:
	// 칸들을 담고 있는 WBP 위젯 이름. ArrangeSlotsInGrid가 이 위젯을 격자로 바꾼다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	FName SlotsContainerName = TEXT("HorizontalBox_Slots");

	// 코스트를 옆에 붙일 제목 TextBlock 이름.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	FName TitleWidgetName = TEXT("Text_Title");

	// @Owner: 황준현 | 2026-11-26. 제목(TitleWidgetName) 글자. 옆에 "선택 중 / 최대" 코스트가 붙는다.
	// 비워 두면 WBP 디자이너에 적힌 글자를 그대로 쓴다.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FText TitleText = FText::FromString(TEXT("코스트"));

	// {0}=선택 중 코스트, {1}=최대 코스트.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|UI|Text")
	FText CostFormat = FText::FromString(TEXT("{0} / {1}"));

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|UI|Color")
	FLinearColor CostColor = FLinearColor(1.f, 0.78f, 0.25f, 1.f);

	// 선택 중 코스트가 최대를 넘었을 때 색.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|UI|Color")
	FLinearColor CostOverColor = FLinearColor(0.95f, 0.25f, 0.22f, 1.f);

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

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UNF_BuildLoadoutSlotWidget> Slot_Active3;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UNF_BuildLoadoutSlotWidget> Slot_Passive2;

	// 제목 옆 "선택 중 / 최대" 코스트 글자. 없으면 ShowCostNextToTitle이 런타임에 만든다.
	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Cost;

private:
	void Refresh();
	void HandleLoadoutChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
	void RefreshCost();

	// ShowCostNextToTitle가 만든 코스트 글자. WidgetTree가 소유한다.
	TWeakObjectPtr<UTextBlock> CostText;
	void UnbindViewModel();
	void HandleSlotClicked(UNF_BuildLoadoutSlotWidget* ClickedSlot);

	// ViewModel LoadoutSlots와 같은 순서.
	TArray<UNF_BuildLoadoutSlotWidget*, TInlineAllocator<9>> GetSlotWidgets() const;

	UPROPERTY(Transient)
	TObjectPtr<UNF_BuildShopViewModel> ViewModel;

	bool bHasShownOnce = false;

	// SetCatalogIcons가 채운다. 스킬처럼 원본 아이콘이 없는 무기·방어구 칸에만 쓴다.
	UPROPERTY(Transient)
	TMap<ENF_WeaponType, TObjectPtr<UTexture2D>> WeaponTypeIcons;

	UPROPERTY(Transient)
	TMap<ENF_ArmorSlot, TObjectPtr<UTexture2D>> ArmorSlotIcons;

	UTexture2D* FindCatalogIcon(const FNF_BuildShopSlotViewData& SlotData) const;
};
