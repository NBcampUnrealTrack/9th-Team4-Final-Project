#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/TimerHandle.h"
#include "NF_BuildShopScreen.generated.h"

class UNF_BuildShopViewModel;
class UNF_BuildLoadoutPanel;

// @Owner: 황준현 | 2026-10-29. Model을 탐색하지 않는 빌드 상점 View.
UCLASS()
class PROJECT_NF_API UNF_BuildShopScreen : public UUserWidget
{
	GENERATED_BODY()

public:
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
	TObjectPtr<UNF_BuildLoadoutPanel> LoadoutPanel;

	// 카탈로그를 화면 위쪽 비율만큼만 쓰고, 아래에 장착 현황 패널을 자동 배치한다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	bool bAutoLayoutLoadout = true;

	// 자동 배치할 패널 WBP(WBP_BuildLoadoutPanel). 비어 있으면 패널을 만들지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Layout")
	TSubclassOf<UNF_BuildLoadoutPanel> LoadoutPanelClass;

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

private:
	void ApplyLoadoutLayout();
	void MakeCatalogScrollable(UWidget* CatalogRoot);
	void RequestApplyEntryHeight();
	void ApplyEntryHeight();

	FTimerHandle EntryHeightTimer;
};
