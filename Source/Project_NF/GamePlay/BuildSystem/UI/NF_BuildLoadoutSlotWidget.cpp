// NF_BuildLoadoutSlotWidget.cpp

#include "GamePlay/BuildSystem/UI/NF_BuildLoadoutSlotWidget.h"
#include "UI/Data/NF_BuildShopSlotViewData.h"
#include "GamePlay/BuildSystem/UI/NF_BuildItemTooltipWidget.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/ScaleBox.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "GamePlay/BuildSystem/UI/NF_BuildWidgetUtils.h"

void UNF_BuildLoadoutSlotWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	// 디자이너 미리보기와 런타임 모두 빈 칸 상태로 시작한다.
	if (!bHasData)
	{
		SlotData = FNF_BuildShopSlotViewData();
		ApplyVisuals();
	}
}

void UNF_BuildLoadoutSlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// @Owner: 황준현 | 2026-11-23. 칸이 작아지면(장착 현황이 5줄일 때 등) 내용이 칸 밖으로 넘치지 않도록
	// VerticalBox_Content를 ScaleBox(축소만)로 감싸 칸 크기에 맞춰 줄인다. WBP에서 이미 감싸 두었으면 그대로 둔다.
	UWidget* Content = WidgetTree ? WidgetTree->FindWidget(TEXT("VerticalBox_Content")) : nullptr;
	UPanelWidget* Outer = Content ? Content->GetParent() : nullptr;
	if (Outer && !Outer->IsA<UScaleBox>())
	{
		UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("ScaleBox_Content"));
		Fit->SetStretch(EStretch::ScaleToFit);
		Fit->SetStretchDirection(EStretchDirection::DownOnly);
		if (NF_BuildWidgetUtils::ReplaceChild(Outer, Content, Fit))
		{
			Fit->SetContent(Content);
		}
	}

	// @Owner: 황준현 | 2026-11-27. ScaleBox 안에서 자동 줄바꿈을 쓰면 크기가 매 프레임 흔들린다.
	// (줄인 폭 → 줄바꿈 증가 → 높이 증가 → 더 줄임 → 줄바꿈 감소 → … 반복) 줄바꿈 대신 한 줄로 두고 ScaleBox가 줄이게 한다.
	if (Content && Content->GetParent() && Content->GetParent()->IsA<UScaleBox>())
	{
		UWidgetTree::ForWidgetAndChildren(Content, [](UWidget* Widget)
		{
			if (UTextBlock* Text = Cast<UTextBlock>(Widget))
			{
				Text->SetAutoWrapText(false);
			}
		});
	}
}

void UNF_BuildLoadoutSlotWidget::SetSlotData(const FNF_BuildShopSlotViewData& InData, bool bAnimate)
{
	const bool bChanged = !bHasData
		|| SlotData.ItemId != InData.ItemId
		|| SlotData.Change != InData.Change;

	SlotData = InData;
	bHasData = true;
	if (bAnimate && bChanged && FlashDuration > 0.f)
	{
		Flash = 1.f;
	}

	ApplyVisuals();
	UpdateTooltip();
	OnSlotDataChanged(SlotData, bChanged);
}

void UNF_BuildLoadoutSlotWidget::ApplyVisuals()
{
	const bool bHasItem = !SlotData.ItemId.IsNone();
	const bool bUnequip = SlotData.Change == ENF_BuildSlotChange::Unequip;

	if (Text_SlotName)
	{
		const bool bExtraSkillSlot = (SlotData.ItemType == ENF_ItemType::ActiveSkill && SlotData.SlotIndex == 2)
			|| (SlotData.ItemType == ENF_ItemType::PassiveSkill && SlotData.SlotIndex == 1);
		Text_SlotName->SetText(bExtraSkillSlot ? SlotData.SlotName : SlotLabel);
	}

	if (Text_ItemName)
	{
		FText Name = EmptyText;
		FLinearColor Color = TextDim;
		if (bHasItem)
		{
			Name = SlotData.ItemName;
			Color = FLinearColor::White;
		}
		else if (bUnequip)
		{
			// 해제 예정이면 기존 아이템 이름을 흐리게 보여준다.
			Name = SlotData.EquippedItemName;
			Color = TextUnequipName;
		}
		Text_ItemName->SetText(Name);
		Text_ItemName->SetColorAndOpacity(FSlateColor(Color));
	}

	const bool bShowHint = bHovered && SlotData.bCanInteract && !SlotData.ActionHint.IsEmpty();
	if (Text_Status && bShowHint)
	{
		Text_Status->SetText(SlotData.ActionHint);
		Text_Status->SetColorAndOpacity(FSlateColor(TextHint));
	}
	else if (Text_Status)
	{
		FText Status = FText::GetEmpty();
		switch (SlotData.Change)
		{
		case ENF_BuildSlotChange::Equip: Status = EquipText; break;
		case ENF_BuildSlotChange::Replace: Status = FText::Format(ReplaceFormat, SlotData.EquippedItemName); break;
		case ENF_BuildSlotChange::Unequip: Status = UnequipText; break;
		default: if (bHasItem) Status = EquippedText; break;
		}
		Text_Status->SetText(Status);
		Text_Status->SetColorAndOpacity(FSlateColor(
			SlotData.Change == ENF_BuildSlotChange::Unchanged ? TextDim : GetOutlineColor()));
	}

	if (Text_Cost)
	{
		Text_Cost->SetText(bHasItem ? FText::Format(CostFormat, FText::AsNumber(SlotData.ItemCost)) : FText::GetEmpty());
	}

	// 아이콘은 스킬만 있다. 없으면 Hidden으로 두어 칸 높이를 유지한다.
	if (Image_Icon)
	{
		if (SlotData.Icon)
		{
			Image_Icon->SetBrushFromTexture(SlotData.Icon);
			Image_Icon->SetColorAndOpacity(bHasItem ? FLinearColor::White : FLinearColor(1.f, 1.f, 1.f, 0.35f));
			Image_Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else if (bShowEmptyIcon && !bHasItem && !bUnequip && SlotData.bIsUnlocked)
		{
			// @Owner: 황준현 | 2026-12-01. 아이콘 없는 빈 칸에는 ⊕를 띄운다.
			Image_Icon->SetBrush(EmptyIconBrush);
			Image_Icon->SetColorAndOpacity(FLinearColor::White);
			Image_Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			Image_Icon->SetVisibility(ESlateVisibility::Hidden);
		}
	}

	UpdateStateBrushes();
	UpdateColors();
}

// @Owner: 황준현 | 2026-12-01. 칸 종류·상태에 맞는 텍스처를 넣는다. 색은 UpdateColors가 그 위에 곱한다.
void UNF_BuildLoadoutSlotWidget::UpdateStateBrushes()
{
	if (!bUseStateBrushes) return;

	const FNF_BuildSlotSkin* Skin = &WeaponArmorSkin;
	if (SlotData.ItemType == ENF_ItemType::ActiveSkill)
	{
		Skin = &ActiveSkin;
	}
	else if (SlotData.ItemType == ENF_ItemType::PassiveSkill)
	{
		Skin = &PassiveSkin;
	}

	const FSlateBrush* Frame = &Skin->EquippedFrame;
	const FSlateBrush* Fill = &Skin->EquippedFill;
	if (SlotData.Change == ENF_BuildSlotChange::Unequip)
	{
		Frame = &Skin->PendingRemoveFrame;
		Fill = &Skin->PendingRemoveFill;
	}
	else if (SlotData.ItemId.IsNone())
	{
		Frame = &Skin->EmptyFrame;
		Fill = &Skin->EmptyFill;
	}

	if (Border_Outline)
	{
		Border_Outline->SetBrush(*Frame);
	}
	if (Border_Body)
	{
		Border_Body->SetBrush(*Fill);
	}
}

void UNF_BuildLoadoutSlotWidget::UpdateTooltip()
{
	if (!TooltipClass || IsDesignTime()) return;

	if (!ItemTooltip)
	{
		ItemTooltip = CreateWidget<UNF_BuildItemTooltipWidget>(this, TooltipClass);
	}
	// 빈 칸은 툴팁을 띄우지 않는다.
	const bool bHasItem = ItemTooltip && ItemTooltip->SetFromSlot(SlotData);
	SetToolTip(bHasItem ? ItemTooltip.Get() : nullptr);
}

FLinearColor UNF_BuildLoadoutSlotWidget::GetOutlineColor() const
{
	switch (SlotData.Change)
	{
	case ENF_BuildSlotChange::Equip: return OutlineEquip;
	case ENF_BuildSlotChange::Replace: return OutlineReplace;
	case ENF_BuildSlotChange::Unequip: return OutlineUnequip;
	default: return SlotData.ItemId.IsNone() ? OutlineEmpty : OutlineEquipped;
	}
}

void UNF_BuildLoadoutSlotWidget::UpdateColors()
{
	const FLinearColor Outline = GetOutlineColor();
	if (Border_Outline)
	{
		Border_Outline->SetBrushColor(Outline);
	}

	if (Border_Body)
	{
		const bool bFilled = !SlotData.ItemId.IsNone() || SlotData.Change == ENF_BuildSlotChange::Unequip;
		const FLinearColor Base = bFilled ? BodyFilled : BodyEmpty;
		FLinearColor Body = FMath::Lerp(Base, Outline, FMath::Clamp(Flash, 0.f, 1.f) * FlashStrength);
		if (bHovered && SlotData.bCanInteract)
		{
			Body = FMath::Lerp(Body, FLinearColor::White, HoverStrength);
		}
		Body.A = Base.A;
		Border_Body->SetBrushColor(Body);
	}
}

void UNF_BuildLoadoutSlotWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (Flash <= 0.f) return;
	Flash = FlashDuration > KINDA_SMALL_NUMBER ? FMath::Max(0.f, Flash - InDeltaTime / FlashDuration) : 0.f;
	UpdateColors();
}

FReply UNF_BuildLoadoutSlotWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && SlotData.bCanInteract)
	{
		OnClicked.Broadcast(this);
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UNF_BuildLoadoutSlotWidget::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	bHovered = true;
	ApplyVisuals();
}

void UNF_BuildLoadoutSlotWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	bHovered = false;
	ApplyVisuals();
}
