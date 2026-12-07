#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/TimerHandle.h"
#include "Styling/SlateTypes.h"
#include "GamePlay/Weapons/Data/NF_WeaponTypes.h"
#include "GamePlay/Armor/Data/NF_ArmorTypes.h"
#include "GamePlay/Skill/Data/NF_SkillTypes.h"
#include "Common/Data/Enum/NF_ItemTypes.h"
#include "NF_BuildShopScreenWidget.generated.h"

class UNF_BuildShopViewModel;
class UNF_BuildLoadoutPanelWidget;
class UNF_BuildCostWarningPopupWidget;
class UButton;
class UNF_BuildItemTooltipWidget;
class UUserWidget;
class UScrollBox;
class UTextBlock;
class UWidgetSwitcher;
class UNF_BuildShopTabButtonWidget;
class UNF_BuildShopTabWidget;
class UWidgetTree;
class UWidget;
class USoundBase;
class APlayerController;
enum class ENF_PlayerActionType : uint8;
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

	// @Owner: 황준현 | 2026-11-30. 스킬 분류(원본 스킬 DA의 SkillCategory). 예: 피해기 = Attack, 유틸기 = Utility·Movement·Search.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout")
	TArray<ENF_SkillCategory> SkillCategories;

	// 이 묶음의 목록(ScrollBox) 위젯 이름. WBP 디자이너에 같은 이름의 ScrollBox가 있으면 새로 만들지 않고 그걸 쓴다.
	// 비우면 "<열 목록 이름>_Group<번호>"를 쓴다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout")
	FName GroupListName;

	// @Owner: 황준현 | 2026-12-02. 행 배치(bRowLayout)일 때 머리글 왼쪽에 놓을 그림(총기·부위 실루엣). 비우면 그림 없음.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout")
	FSlateBrush Icon;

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

	// @Owner: 황준현 | 2026-12-02. 켜면 격자 대신 묶음마다 한 줄을 위아래로 쌓는다.
	// 한 줄 = [머리글(그림 + 이름) | 구분선 | 엔트리를 가로로 나열]. Columns는 쓰지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout|Row")
	bool bRowLayout = false;

	// 줄 배경(CategoryRow 등).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout|Row", meta = (EditCondition = "bRowLayout"))
	FSlateBrush RowBackground;

	// 머리글과 엔트리 사이 세로 구분선.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout|Row", meta = (EditCondition = "bRowLayout"))
	FSlateBrush RowDivider;

	// 줄 안쪽 여백.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout|Row", meta = (EditCondition = "bRowLayout"))
	FMargin RowPadding = FMargin(12.f, 8.f);

	// 줄 사이 간격(px).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout|Row", meta = (EditCondition = "bRowLayout", ClampMin = "0"))
	float RowGap = 12.f;

	// 머리글(그림 + 이름) 폭과 그 안의 그림 칸 폭(px).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout|Row", meta = (EditCondition = "bRowLayout", ClampMin = "0"))
	float RowHeaderWidth = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout|Row", meta = (EditCondition = "bRowLayout", ClampMin = "0"))
	float RowIconWidth = 120.f;

	// 머리글 이름 글자 크기.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout|Row", meta = (EditCondition = "bRowLayout", ClampMin = "6"))
	int32 RowLabelSize = 24;

	// 엔트리 한 장 크기(엔트리의 CatalogEntrySizeBoxName SizeBox에 넣는다). 0이면 그 축은 건드리지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout|Row", meta = (EditCondition = "bRowLayout"))
	FVector2D RowEntrySize = FVector2D(245.f, 90.f);

	// 엔트리 사이 가로 간격(px).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout|Row", meta = (EditCondition = "bRowLayout", ClampMin = "0"))
	float RowEntryGap = 12.f;
};

// @Owner: 황준현 | 2026-11-19. 상점 상단 탭 하나(무기/장비/스킬). 탭을 누르면 ListNames 목록이 든 카탈로그 열만 보인다.
USTRUCT(BlueprintType)
struct FNF_BuildShopCategoryTab
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout")
	FText Label;

	// 이 탭에 넣을 카탈로그 목록(ScrollBox) 이름. 목록이 든 열(VerticalBox)째로 탭 화면에 옮겨진다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|Layout")
	TArray<FName> ListNames;
};

// @Owner: 황준현 | 2026-12-01. 카탈로그 엔트리 한 종류의 버튼 스타일. 선택된 항목은 Selected를 쓴다.
USTRUCT(BlueprintType)
struct FNF_BuildEntryStyle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|UI")
	FButtonStyle Default;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|UI")
	FButtonStyle Selected;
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
	//추가: 화면이 닫힐 때 델리게이트 바인딩 해제
	virtual void NativeDestruct() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    //추가: 컨트롤러가 보낸 키 신호(OnPlayerBindingSkill)를 받는 함수
	void OnPlayerBindingSkill(APlayerController* SendController, ENF_PlayerActionType PlayerActionType);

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

	// @Owner: 황준현 | 2026-12-01. 켜면 엔트리 버튼 스타일을 아이템 종류·선택 여부에 맞게 바꾼다(무기/장비 카드, 액티브/패시브 줄).
	// 엔트리 WBP 안의 첫 번째 UButton에 적용한다. 등록되지 않은 종류는 건드리지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|UI|Style")
	bool bApplyEntryStyles = false;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|UI|Style", meta = (EditCondition = "bApplyEntryStyles"))
	TMap<ENF_ItemType, FNF_BuildEntryStyle> EntryStyles;

	// @Owner: 황준현 | 2026-11-12. 적용 버튼. ViewModel의 bCanApplyBuild에 맞춰 활성/비활성된다.
	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UButton> BTN_ApplyBuild;

	// 빌드 적용이 서버에서 성공으로 확정되면 재생할 효과음. 비어 있으면 재생하지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Sound")
	TObjectPtr<USoundBase> ApplySuccessSound;

	// 적용 효과음 볼륨 배율. 오디오 설정의 SFX/마스터 볼륨이 여기에 곱해진다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Sound", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "2.0"))
	float ApplySuccessVolume = 1.f;

	// 적용 효과음 피치. 1이 원래 음높이.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Sound", meta = (ClampMin = "0.1", UIMin = "0.5", UIMax = "2.0"))
	float ApplySuccessPitch = 1.f;

	// 코스트 초과 팝업. 디자이너에 직접 배치했다면 그 위젯을 쓰고, 없으면 CostWarningPopupClass로 만든다.
	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UNF_BuildCostWarningPopupWidget> CostWarningPopup;

	// @Owner: 황준현 | 2026-11-19. 액티브 스킬 칸 선택 팝업(WBP_ActiveSlotSelect) 위젯 이름. 부모가 NF_BuildActiveSlotSelectWidget이면 ViewModel을 넘긴다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|UI")
	FName SlotSelectPopupName = TEXT("SlotSelectPopup");

	// @Owner: 황준현 | 2026-11-20. 1920x1080 기준으로 그려 ScaleBox로 창 크기에 맞추는 캔버스 이름. 자동 팝업도 이 안에 놓는다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	FName ScaledCanvasName = TEXT("CanvasPanel_Shop");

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

	// @Owner: 황준현 | 2026-11-19. 화면 전체를 덮는 큰 프레임 안에 [탭 + 카테고리 화면 | 장착 현황]을 놓는다.
	// 켜면 bAutoLayoutLoadout(카탈로그 아래 패널) 배치 대신 이 배치를 쓴다. WBP 위젯은 이름으로 찾아 옮긴다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	bool bUseCategoryTabs = true;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	TArray<FNF_BuildShopCategoryTab> CategoryTabs;

	// 프레임 배경을 복사해 올 기존 배경 Border. 없으면 FallbackFrameColor를 쓴다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	FName BackgroundWidgetName = TEXT("Border_0");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	FLinearColor FallbackFrameColor = FLinearColor(0.02f, 0.025f, 0.035f, 0.9f);

	// 프레임과 화면 가장자리 사이 여백, 프레임 안쪽 여백.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	FMargin ShopFrameMargin = FMargin(0.f);

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	FMargin ShopFramePadding = FMargin(32.f, 24.f);

	// 프레임 맨 위 줄 왼쪽/오른쪽에 놓을 WBP 위젯(제목, 코스트).
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	FName TitleWidgetName = TEXT("Text_Title");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	FName CostWidgetName = TEXT("HorizontalBox_Cost");

	// 켜면 원래 코스트 위젯(CostWidgetName)을 숨기고, 장착 현황 제목 옆에 "선택 중 코스트 / 최대 코스트"를 띄운다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	bool bShowCostInLoadout = true;

	// 장착 현황 아래에 놓을 WBP 위젯. 검증 문구는 한 줄, 버튼들은 그 아래 한 줄에 오른쪽 정렬로 놓는다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	FName ValidationWidgetName = TEXT("Text_Validation");

	// 왼쪽부터 놓을 버튼 순서.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	TArray<FName> FooterButtonNames = {TEXT("BTN_ApplyBuild"), TEXT("BTN_CancelBuild")};

	// 오른쪽 장착 현황 영역이 차지할 가로 비율(0~1).
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs", meta = (ClampMin = "0.15", ClampMax = "0.6"))
	float LoadoutWidthRatio = 0.3f;

	// 장착 현황 칸을 몇 열 격자로 놓을지. 0이면 WBP 배치 그대로.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs", meta = (ClampMin = "0"))
	int32 LoadoutGridColumns = 2;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	FMargin LoadoutGridPadding = FMargin(6.f);

	// 탭 버튼 모양. bOverrideTabButtonStyle을 켜면 TabButtonStyle(텍스처 등)을 쓴다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	bool bOverrideTabButtonStyle = false;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs", meta = (EditCondition = "bOverrideTabButtonStyle"))
	FButtonStyle TabButtonStyle;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	FLinearColor TabSelectedColor = FLinearColor(0.85f, 0.66f, 0.2f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	FLinearColor TabIdleColor = FLinearColor(0.12f, 0.12f, 0.12f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	FLinearColor TabLabelSelectedColor = FLinearColor(0.05f, 0.04f, 0.03f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	FLinearColor TabLabelIdleColor = FLinearColor(0.85f, 0.82f, 0.75f, 1.f);

	// 탭 글자 크기와 버튼 최소 너비. 글꼴은 제목(TitleWidgetName) 글꼴을 따른다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs", meta = (ClampMin = "6"))
	int32 TabLabelSize = 18;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	float TabMinWidth = 180.f;

	// @Owner: 황준현 | 2026-11-19. 탭 WBP(WBP_BuildShopTab). 정하면 런타임 배치에서도 기본 버튼 대신 이 WBP로 탭을 만든다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout|Tabs")
	TSubclassOf<UNF_BuildShopTabWidget> TabWidgetClass;

	// 열린 탭. 0부터.
	UFUNCTION(BlueprintCallable, Category = "NF|Build|UI")
	void SelectCategoryTab(int32 TabIndex);

	UFUNCTION(BlueprintPure, Category = "NF|Build|UI")
	int32 GetActiveCategoryTab() const { return ActiveTabIndex; }

	// 탭 배치를 WBP 디자이너에 구워 넣으면 생기는 탭 전환기. 있으면 런타임 재배치 없이 연결만 한다.
	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UWidgetSwitcher> WidgetSwitcher_Categories;

public:
	// 탭 배치를 위젯 트리에 적용한다. WBP에 탭 배치가 없을 때 런타임에서 쓴다.
	// 이미 탭 배치가 있거나 필요한 위젯이 없으면 false.
	bool BuildTabbedLayoutInTree(UWidgetTree& Tree, TArray<UWidget*>& OutNewWidgets) const;

	// 탭 줄의 기본 버튼(SizeBox_Tab_n/BTN_Tab_n)을 TabClass 인스턴스(Tab_n)로 바꾼다. 바꾼 탭이 하나라도 있으면 true.
	bool ReplaceTabButtonsInTree(UWidgetTree& Tree, TSubclassOf<UNF_BuildShopTabWidget> TabClass, TArray<UWidget*>& OutNewWidgets) const;

	// @Owner: 황준현 | 2026-11-30. 카탈로그 열 하나를 묶음 격자(제목 + 목록)로 나눈다. 런타임과 WBP 디자이너 굽기에 같이 쓴다.
	// 이미 나눠져 있거나(묶음 목록이 트리에 있음) 원래 목록·열을 찾지 못하면 false.
	bool BuildCatalogGroupsInTree(UWidgetTree& Tree, const FNF_BuildCatalogGroupLayout& Layout, TArray<UWidget*>& OutNewWidgets) const;
	static FName GetGroupListName(const FNF_BuildCatalogGroupLayout& Layout, int32 GroupIndex);
	const TArray<FNF_BuildCatalogGroupLayout>& GetCatalogGroupLayouts() const { return CatalogGroupLayouts; }

	inline static const FName CategorySwitcherName = TEXT("WidgetSwitcher_Categories");
	inline static const FName LoadoutPanelWidgetName = TEXT("LoadoutPanel");

	int32 GetLoadoutGridColumns() const { return LoadoutGridColumns; }
	const FMargin& GetLoadoutGridPadding() const { return LoadoutGridPadding; }
	bool ShowsCostInLoadout() const { return bShowCostInLoadout; }

private:
	bool BuildTabbedLayout();
	void FinishTabbedLayout(UWidgetSwitcher* Switcher);
	void ApplyCostWarningLayout();
	void UpdateApplyButton();
	void HandleBuildApplied();
	void ApplyLoadoutLayout();
	void MakeCatalogScrollable(UWidget* CatalogRoot);
	void RequestApplyEntryHeight();
	void ApplyEntryHeight();
	void ApplyEntryTooltips();
	void BuildCatalogGroups();
	void DistributeGroupedEntries();
	// @Owner: 황준현 | 2026-12-02. bRowLayout인 열을 [머리글 | 구분선 | 가로 목록] 줄들로 만든다. BuildCatalogGroupsInTree에서 부른다.
	void BuildCatalogRowsInTree(UWidgetTree& Tree, const FNF_BuildCatalogGroupLayout& Layout, class UVerticalBox* Column,
		const FSlateFontInfo& BaseFont, TArray<UWidget*>& OutNewWidgets) const;
	static bool MatchesGroup(const FNF_BuildCatalogGroup& Group, const FNF_BuildShopItemViewData& Item);

	FTimerHandle EntryHeightTimer;
	FDelegateHandle BuildAppliedHandle;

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

	// BuildTabbedLayout이 만든 탭 화면 전환기와 탭 버튼. WidgetTree가 소유한다.
	TWeakObjectPtr<UWidgetSwitcher> CategorySwitcher;
	TArray<TWeakObjectPtr<UNF_BuildShopTabButtonWidget>> TabButtons;
	TArray<TWeakObjectPtr<UTextBlock>> TabLabels;
	TArray<TWeakObjectPtr<UNF_BuildShopTabWidget>> TabWidgets;
	int32 ActiveTabIndex = 0;
};
