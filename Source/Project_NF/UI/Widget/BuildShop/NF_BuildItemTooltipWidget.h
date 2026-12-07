// NF_BuildItemTooltipWidget.h

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Common/Data/Enum/NF_ItemTypes.h"
#include "NF_BuildItemTooltipWidget.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;
struct FNF_BuildShopItemViewData;
struct FNF_BuildShopSlotViewData;

/**
 * @Owner: 황준현 | 2026-11-12. 빌드 상점 아이템 툴팁(WBP_BuildItemTooltip의 부모).
 * 카탈로그 항목과 장착 현황 칸에 SetToolTip으로 붙어, 마우스를 올리면 커서 옆에 표시된다.
 * 내용은 ViewModel이 원본 DA에서 읽어 둔 값(설명, 수치)을 그대로 보여준다.
 *  - Text_Name, Text_Type, Text_Cost, Text_Description, Text_Stats, Image_Icon (모두 선택)
 */
UCLASS(Abstract)
class PROJECT_NF_API UNF_BuildItemTooltipWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetFromCatalogItem(const FNF_BuildShopItemViewData& Item);
	// 해제 예정 칸이면 기존 장착 아이템 기준으로 보여준다. 표시할 아이템이 없으면 false.
	bool SetFromSlot(const FNF_BuildShopSlotViewData& SlotData);

protected:
	virtual void NativePreConstruct() override;

	// WBP에서 추가 연출이 필요할 때 사용.
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Build|UI")
	void OnTooltipContentChanged();

	// {0} = 코스트
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FText CostFormat = FText::FromString(TEXT("코스트 {0}"));

	// 설명이 비어 있을 때 표시할 문구. 비우면 설명 줄을 숨긴다.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FText EmptyDescriptionText;

	// 수치 줄 앞에 붙는 기호.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FString StatBullet = TEXT("· ");

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Name;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Type;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Cost;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Description;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Stats;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Image_Icon;

private:
	void Apply(const FText& Name, ENF_ItemType ItemType, int32 Cost, UTexture2D* Icon,
		const FText& Description, const TArray<FText>& StatLines);
	static FText GetTypeLabel(ENF_ItemType ItemType);
};
