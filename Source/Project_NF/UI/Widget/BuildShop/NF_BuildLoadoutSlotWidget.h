// NF_BuildLoadoutSlotWidget.h

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Data/Struct/NF_BuildShopSlotViewData.h"
#include "NF_BuildLoadoutSlotWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UNF_BuildItemTooltipWidget;
class UNF_BuildLoadoutSlotWidget;

DECLARE_MULTICAST_DELEGATE_OneParam(FNF_OnLoadoutSlotClicked, UNF_BuildLoadoutSlotWidget*);

// @Owner: 황준현 | 2026-12-01. 칸 종류(무기·장비/액티브/패시브) 하나의 상태별 텍스처.
// Frame은 Border_Outline, Fill은 Border_Body에 들어간다. 테두리 색(Outline*)은 그 위에 곱해진다.
USTRUCT(BlueprintType)
struct FNF_BuildSlotSkin
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|UI")
	FSlateBrush EmptyFrame;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|UI")
	FSlateBrush EmptyFill;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|UI")
	FSlateBrush EquippedFrame;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|UI")
	FSlateBrush EquippedFill;
};

/**
 * @Owner: 황준현 | 2026-11-10. 장착 현황 패널의 한 칸(WBP_BuildLoadoutSlot의 부모).
 * 모양은 WBP에서 만들고, 아래 이름의 위젯만 맞추면 데이터/색/깜빡임은 여기서 처리한다.
 *  - Border_Outline (필수): 테두리 색이 바뀌는 바깥 Border
 *  - Text_ItemName  (필수): 아이템 이름
 *  - Border_Body, Image_Icon, Text_SlotName, Text_Status, Text_Cost (선택)
 */
UCLASS(Abstract)
class PROJECT_NF_API UNF_BuildLoadoutSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// bAnimate가 true이고 내용이 바뀌었으면 칸을 잠깐 강조한다.
	void SetSlotData(const FNF_BuildShopSlotViewData& InData, bool bAnimate);

	UFUNCTION(BlueprintPure, Category = "NF|Build|UI")
	FNF_BuildShopSlotViewData GetSlotData() const { return SlotData; }

	// @Owner: 황준현 | 2026-11-12. 클릭할 수 있는 칸(SlotData.bCanInteract)을 왼쪽 클릭하면 호출된다.
	FNF_OnLoadoutSlotClicked OnClicked;

	// @Owner: 황준현 | 2026-12-06. 이 칸이 열리는 플레이어 레벨. 잠긴 칸(SlotData.bIsUnlocked == false)에 "레벨 N 해금"으로 띄운다.
	// 0이면 레벨 없이 LockedText를 띄운다. 패널이 플레이어 데이터(DA_NF_PlayerDataAsset)에서 읽어 넘긴다.
	void SetUnlockLevel(int32 InLevel);

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

	// WBP에서 추가 연출(애니메이션, 사운드 등)이 필요할 때 사용. bChanged=직전 표시와 달라졌는지.
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Build|UI")
	void OnSlotDataChanged(const FNF_BuildShopSlotViewData& NewData, bool bChanged);

	// 칸 제목. 패널 WBP에서 인스턴스마다 지정한다(무기, 머리, ...).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Build|UI")
	FText SlotLabel = FText::FromString(TEXT("슬롯"));

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FText EmptyText = FText::FromString(TEXT("비어 있음"));

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FText EquippedText = FText::FromString(TEXT("장착 중"));

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FText EquipText = FText::FromString(TEXT("장착 예정"));

	// {0} = 기존 아이템 이름
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FText ReplaceFormat = FText::FromString(TEXT("교체 예정 (기존: {0})"));

	// {0} = 코스트
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FText CostFormat = FText::FromString(TEXT("코스트 {0}"));

	// @Owner: 황준현 | 2026-12-06. 잠긴 칸 문구. {0} = 해금 레벨.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FText LockedFormat = FText::FromString(TEXT("레벨 {0} 해금"));

	// 해금 레벨을 모를 때의 잠긴 칸 문구.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FText LockedText = FText::FromString(TEXT("잠김"));

	// 잠긴 칸 전체의 불투명도(0~1). 낮을수록 어둡게 보인다.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color", meta = (ClampMin = "0", ClampMax = "1"))
	float LockedOpacity = 0.45f;

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color")
	FLinearColor OutlineEmpty = FLinearColor(0.18f, 0.19f, 0.22f, 1.f);

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color")
	FLinearColor OutlineEquipped = FLinearColor(0.55f, 0.57f, 0.62f, 1.f);

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color")
	FLinearColor OutlineEquip = FLinearColor(0.25f, 0.85f, 0.35f, 1.f);

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color")
	FLinearColor OutlineReplace = FLinearColor(1.0f, 0.75f, 0.15f, 1.f);

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color")
	FLinearColor BodyFilled = FLinearColor(0.06f, 0.07f, 0.09f, 0.92f);

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color")
	FLinearColor BodyEmpty = FLinearColor(0.04f, 0.045f, 0.055f, 0.75f);

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color")
	FLinearColor TextDim = FLinearColor(0.55f, 0.57f, 0.62f, 1.f);

	// 변경 시 배경이 테두리 색으로 밝아졌다가 돌아오는 시간(초). 0이면 깜빡임 없음.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color", meta = (ClampMin = "0"))
	float FlashDuration = 0.45f;

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color", meta = (ClampMin = "0", ClampMax = "1"))
	float FlashStrength = 0.55f;

	// 클릭할 수 있는 칸에 마우스를 올렸을 때 배경을 밝히는 정도(0~1). 상태 줄에는 동작 안내가 나온다.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color", meta = (ClampMin = "0", ClampMax = "1"))
	float HoverStrength = 0.12f;

	// 마우스를 올렸을 때 커서 옆에 띄울 아이템 툴팁(WBP_BuildItemTooltip). 비어 있으면 툴팁 없음.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI")
	TSubclassOf<UNF_BuildItemTooltipWidget> TooltipClass;

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Color")
	FLinearColor TextHint = FLinearColor(0.95f, 0.95f, 0.98f, 1.f);

	// @Owner: 황준현 | 2026-12-01. 켜면 칸 종류·상태에 맞는 텍스처를 Border_Outline/Border_Body에 넣는다.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Style")
	bool bUseStateBrushes = false;

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Style", meta = (EditCondition = "bUseStateBrushes"))
	FNF_BuildSlotSkin WeaponArmorSkin;

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Style", meta = (EditCondition = "bUseStateBrushes"))
	FNF_BuildSlotSkin ActiveSkin;

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Style", meta = (EditCondition = "bUseStateBrushes"))
	FNF_BuildSlotSkin PassiveSkin;

	// 켜면 빈 칸(잠기지 않음, 해제 예정 아님)의 Image_Icon에 EmptyIconBrush(⊕)를 띄운다.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Style")
	bool bShowEmptyIcon = false;

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Style", meta = (EditCondition = "bShowEmptyIcon"))
	FSlateBrush EmptyIconBrush;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidget))
	TObjectPtr<UBorder> Border_Outline;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidget))
	TObjectPtr<UTextBlock> Text_ItemName;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UBorder> Border_Body;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Image_Icon;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_SlotName;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Status;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Cost;

private:
	void ApplyVisuals();
	void UpdateTooltip();
	void UpdateColors();
	void UpdateStateBrushes();
	FLinearColor GetOutlineColor() const;

	UPROPERTY(Transient)
	FNF_BuildShopSlotViewData SlotData;

	UPROPERTY(Transient)
	TObjectPtr<UNF_BuildItemTooltipWidget> ItemTooltip;

	bool bHasData = false;
	bool bHovered = false;
	float Flash = 0.f;
	int32 UnlockLevel = 0;
};
