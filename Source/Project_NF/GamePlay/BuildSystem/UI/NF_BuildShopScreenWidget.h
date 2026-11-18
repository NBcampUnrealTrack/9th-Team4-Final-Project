#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/TimerHandle.h"
#include "GamePlay/Combat/Weapons/NF_WeaponTypes.h"
#include "GamePlay/Combat/Armor/NF_ArmorTypes.h"
#include "NF_BuildShopScreenWidget.generated.h"

class UNF_BuildShopViewModel;
class UNF_BuildLoadoutPanelWidget;
class UNF_BuildCostWarningPopupWidget;
class UButton;
class UNF_BuildItemTooltipWidget;
class UUserWidget;
class UScrollBox;
struct FNF_BuildShopItemViewData;

// @Owner: 황준현 | 2026-11-18. 카탈로그 열 안의 묶음 하나(예: 돌격소총, 머리). 격자 칸 하나가 된다.
// 항목이 WeaponTypes 또는 ArmorSlots 중 하나에 해당하면 이 묶음에 들어간다.
USTRUCT(BlueprintType)
struct FNF_BuildCatalogGroup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout")
	FText Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout")
	TArray<ENF_WeaponType> WeaponTypes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout")
	TArray<ENF_ArmorSlot> ArmorSlots;
};

// 카탈로그 열 하나(무기, 장비 등)를 묶음 격자로 나누는 설정.
USTRUCT(BlueprintType)
struct FNF_BuildCatalogGroupLayout
{
	GENERATED_BODY()

	// BP가 이 열의 엔트리를 넣는 원래 목록. 엔트리는 여기서 묶음 목록으로 옮겨진다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout")
	FName ListName;

	// 묶음을 몇 열로 배치할지. 2면 2x2, 1이면 위아래로 쌓는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout", meta = (ClampMin = "1"))
	int32 Columns = 2;

	// 어느 묶음에도 해당하지 않는 항목은 마지막 묶음에 넣는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout")
	TArray<FNF_BuildCatalogGroup> Groups;
};

// @Owner: 황준현 | 2026-10-29. Model을 탐색하지 않는 빌드 상점 View.
UCLASS()
class PROJECT_NF_API UNF_BuildShopScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UNF_BuildShopScreenWidget(const FObjectInitializer& ObjectInitializer);

	bool SetShopViewModel(UNF_BuildShopViewModel* InViewModel);

	UFUNCTION(BlueprintPure, Category = "NF|Build|UI")
	UNF_BuildShopViewModel* GetShopViewModel() const { return ShopViewModel; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|UI")
	FName ViewModelSlotName = TEXT("BuildShopVM");

	UPROPERTY(Transient, BlueprintReadOnly, Category = "NF|Build|UI")
	TObjectPtr<UNF_BuildShopViewModel> ShopViewModel;

	// @Owner: 황준현 | 2026-11-10. 디자이너에 직접 배치했다면 그 패널을 쓰고, 없으면 자동으로 만든다.
	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UNF_BuildLoadoutPanelWidget> LoadoutPanel;

	// 카탈로그를 화면 위쪽 비율만큼만 쓰고, 아래에 장착 현황 패널을 자동 배치한다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	bool bAutoLayoutLoadout = true;

	// 자동 배치할 패널 WBP(WBP_BuildLoadoutPanel). 비어 있으면 패널을 만들지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	TSubclassOf<UNF_BuildLoadoutPanelWidget> LoadoutPanelClass;

	// 카탈로그 영역이 끝나는 화면 세로 비율(0~1). 3/5 = 0.6.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout", meta = (ClampMin = "0.2", ClampMax = "0.95"))
	float CatalogHeightRatio = 0.6f;

	// 카탈로그 4열을 감싸는 위젯 이름. 이 위젯(또는 Canvas에 놓인 가장 가까운 부모)의 아래쪽을 잘라낸다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	FName CatalogWidgetName = TEXT("HorizontalBox_Categories");

	// 장착 현황 패널 여백. Top=카탈로그와의 간격, Bottom=화면 아래와의 간격.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	FMargin LoadoutPanelPadding = FMargin(0.f, 12.f, 0.f, 16.f);

	// 카탈로그 엔트리(WBP_BuildCatalogEntry) 한 줄 높이. 0 이하이면 WBP 설정을 그대로 쓴다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	float CatalogEntryHeight = 42.f;

	// 엔트리 안에서 높이를 정하는 SizeBox 이름.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	FName CatalogEntrySizeBoxName = TEXT("SizeBox_Root");

	// @Owner: 황준현 | 2026-11-12. 카탈로그 엔트리에 붙일 아이템 툴팁(WBP_BuildItemTooltip). 비어 있으면 툴팁 없음.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|UI")
	TSubclassOf<UNF_BuildItemTooltipWidget> ItemTooltipClass;

	// 엔트리 WBP에서 아이템 데이터(FNF_BuildShopItemViewData)를 담은 변수 이름.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|UI")
	FName CatalogEntryItemDataName = TEXT("ItemData");

	// @Owner: 황준현 | 2026-11-16. 고르면 코스트 상한을 넘는 엔트리에 곱할 색. 누르면 경고 팝업이 뜬다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|UI")
	FLinearColor OverCostEntryColor = FLinearColor(1.f, 0.45f, 0.45f, 0.55f);

	// @Owner: 황준현 | 2026-11-12. 적용 버튼. ViewModel의 bCanApplyBuild에 맞춰 활성/비활성된다.
	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UButton> BTN_ApplyBuild;

	// 코스트 초과 팝업. 디자이너에 직접 배치했다면 그 위젯을 쓰고, 없으면 CostWarningPopupClass로 만든다.
	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UNF_BuildCostWarningPopupWidget> CostWarningPopup;

	// 자동 배치할 팝업 WBP(WBP_BuildCostWarningPopup). 비어 있으면 팝업을 만들지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	TSubclassOf<UNF_BuildCostWarningPopupWidget> CostWarningPopupClass;

	// 장착 현황 패널이 있으면 팝업을 카탈로그와 패널 사이(패널 바로 위)에 놓아 카탈로그를 가리지 않게 한다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	bool bPlaceCostWarningAboveLoadout = true;

	// 팝업 아래쪽과 장착 현황 패널 사이 간격(px).
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	float CostWarningPopupGap = 2.f;

	// 패널이 없을 때(또는 위 옵션을 끈 경우) 팝업 중심이 놓일 화면 비율 위치(0~1).
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	FVector2D CostWarningPopupAnchor = FVector2D(0.5f, 0.42f);

	// @Owner: 황준현 | 2026-11-18. 카탈로그 열을 종류·부위별 묶음 격자로 나눈다(무기 2x2, 장비 머리/상의/하의). 비우면 나누지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Groups")
	TArray<FNF_BuildCatalogGroupLayout> CatalogGroupLayouts;

	// 묶음 제목 글자 크기와 배경색. 글꼴은 그 열 제목의 글꼴을 따른다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Groups", meta = (ClampMin = "6"))
	int32 GroupLabelSize = 14;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Groups")
	FLinearColor GroupHeaderColor = FLinearColor(0.02f, 0.025f, 0.035f, 0.75f);

	// 묶음 사이 간격.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Groups")
	FMargin GroupPadding = FMargin(2.f);

private:
	void ApplyCostWarningLayout();
	void UpdateApplyButton();
	void ApplyLoadoutLayout();
	void MakeCatalogScrollable(UWidget* CatalogRoot);
	void RequestApplyEntryHeight();
	void ApplyEntryHeight();
	void ApplyEntryTooltips();
	void BuildCatalogGroups();
	void DistributeGroupedEntries();
	static bool MatchesGroup(const FNF_BuildCatalogGroup& Group, const FNF_BuildShopItemViewData& Item);

	FTimerHandle EntryHeightTimer;

	// 엔트리별 툴팁. 엔트리가 다시 만들어지면 다음 갱신 때 정리된다.
	UPROPERTY(Transient)
	TMap<TObjectPtr<UUserWidget>, TObjectPtr<UNF_BuildItemTooltipWidget>> EntryTooltips;

	// BuildCatalogGroups가 만든 목록. BuiltGroupLayouts[i]는 CatalogGroupLayouts[i]에 대응한다.
	// 위젯은 WidgetTree가 소유하므로 약한 참조로 둔다.
	struct FBuiltGroupLayout
	{
		TWeakObjectPtr<UScrollBox> SourceList;
		TArray<TWeakObjectPtr<UScrollBox>> GroupLists;
	};
	TArray<FBuiltGroupLayout> BuiltGroupLayouts;
};
