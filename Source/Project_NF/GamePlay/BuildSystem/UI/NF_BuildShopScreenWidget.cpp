#include "NF_BuildShopScreenWidget.h"
#include "UI/ViewModel/BuildShop/NF_BuildShopViewModel.h"
#include "INotifyFieldValueChanged.h"
#include "InputCoreTypes.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"
#include "Engine/World.h"
#include "GamePlay/BuildSystem/UI/NF_BuildLoadoutPanelWidget.h"
#include "GamePlay/BuildSystem/UI/NF_BuildCostWarningPopupWidget.h"
#include "GamePlay/BuildSystem/UI/NF_BuildItemTooltipWidget.h"
#include "Components/Button.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/ScrollBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBoxSlot.h"
#include "TimerManager.h"
#include "Components/Border.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "UI/Data/NF_BuildShopItemViewData.h"

UNF_BuildShopScreenWidget::UNF_BuildShopScreenWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 기본 묶음. 권총은 한 종류뿐이라 기관단총과 같은 칸에 둔다. WBP Class Defaults에서 바꿀 수 있다.
	auto AddLayout = [this](const TCHAR* ListName, int32 Columns) -> FNF_BuildCatalogGroupLayout&
	{
		FNF_BuildCatalogGroupLayout& Layout = CatalogGroupLayouts.AddDefaulted_GetRef();
		Layout.ListName = ListName;
		Layout.Columns = Columns;
		return Layout;
	};
	auto AddGroup = [](FNF_BuildCatalogGroupLayout& Layout, const TCHAR* Label,
		std::initializer_list<ENF_WeaponType> WeaponTypes, std::initializer_list<ENF_ArmorSlot> ArmorSlots)
	{
		FNF_BuildCatalogGroup& Group = Layout.Groups.AddDefaulted_GetRef();
		Group.Label = FText::FromString(Label);
		Group.WeaponTypes = WeaponTypes;
		Group.ArmorSlots = ArmorSlots;
	};

	FNF_BuildCatalogGroupLayout& Weapons = AddLayout(TEXT("ScrollBox_Weapons"), 2);
	AddGroup(Weapons, TEXT("돌격소총"), {ENF_WeaponType::AR}, {});
	AddGroup(Weapons, TEXT("기관단총 · 권총"), {ENF_WeaponType::SMG, ENF_WeaponType::Pistol}, {});
	AddGroup(Weapons, TEXT("산탄총"), {ENF_WeaponType::SG}, {});
	AddGroup(Weapons, TEXT("저격소총"), {ENF_WeaponType::SR}, {});

	// 장비는 세 부위를 위아래로 쌓는다.
	FNF_BuildCatalogGroupLayout& Armor = AddLayout(TEXT("ScrollBox_Armor"), 1);
	AddGroup(Armor, TEXT("머리"), {}, {ENF_ArmorSlot::HeadArmor});
	AddGroup(Armor, TEXT("상의"), {}, {ENF_ArmorSlot::BodyArmor});
	AddGroup(Armor, TEXT("하의"), {}, {ENF_ArmorSlot::LegArmor});
}

bool UNF_BuildShopScreenWidget::SetShopViewModel(UNF_BuildShopViewModel* InViewModel)
{
	// 이전 ViewModel에 걸어 둔 카탈로그 변경 알림과 패널 연결을 먼저 정리한다.
	if (IsValid(ShopViewModel))
	{
		ShopViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
	if (IsValid(LoadoutPanel))
	{
		LoadoutPanel->SetShopViewModel(nullptr);
	}
	if (IsValid(CostWarningPopup))
	{
		CostWarningPopup->SetShopViewModel(nullptr);
	}

	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this);
	if (!View) return false;

	ShopViewModel = InViewModel;
	TScriptInterface<INotifyFieldValueChanged> Source;
	Source.SetObject(InViewModel);
	Source.SetInterface(Cast<INotifyFieldValueChanged>(InViewModel));
	if (!View->SetViewModel(ViewModelSlotName, Source))
	{
		ShopViewModel = nullptr;
		UE_LOG(LogTemp, Error, TEXT("BuildShop WBP %s requires a Manual ViewModel slot named %s."),
			*GetName(), *ViewModelSlotName.ToString());
		return false;
	}

	if (IsValid(InViewModel))
	{
		if (IsValid(LoadoutPanel))
		{
			LoadoutPanel->SetShopViewModel(InViewModel);
		}
		if (IsValid(CostWarningPopup))
		{
			CostWarningPopup->SetShopViewModel(InViewModel);
		}

		// 코스트 초과 등으로 적용할 수 없으면 버튼을 비활성화한다.
		const UE::FieldNotification::FFieldId ApplyField = InViewModel->GetFieldNotificationDescriptor().GetField(
			InViewModel->GetClass(), TEXT("bCanApplyBuild"));
		if (ensure(ApplyField.IsValid()))
		{
			InViewModel->AddFieldValueChangedDelegate(ApplyField,
				INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateWeakLambda(this,
					[this](UObject*, UE::FieldNotification::FFieldId) { UpdateApplyButton(); }));
		}

		// WBP가 CatalogItems 변경 때 엔트리를 다시 만들므로, 그 다음 틱에 엔트리 높이를 맞춘다.
		const UE::FieldNotification::FFieldId CatalogField = InViewModel->GetFieldNotificationDescriptor().GetField(
			InViewModel->GetClass(), TEXT("CatalogItems"));
		if (CatalogField.IsValid())
		{
			InViewModel->AddFieldValueChangedDelegate(CatalogField,
				INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateWeakLambda(this,
					[this](UObject*, UE::FieldNotification::FFieldId) { RequestApplyEntryHeight(); }));
		}
		RequestApplyEntryHeight();
	}
	UpdateApplyButton();
	return true;
}

void UNF_BuildShopScreenWidget::UpdateApplyButton()
{
	if (IsValid(BTN_ApplyBuild))
	{
		BTN_ApplyBuild->SetIsEnabled(IsValid(ShopViewModel) && ShopViewModel->CanApplyBuild());
	}
}

void UNF_BuildShopScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	ApplyLoadoutLayout();
	BuildCatalogGroups();
	ApplyCostWarningLayout();
	UpdateApplyButton();
}

// @Owner: 황준현 | 2026-11-12. 코스트 초과 팝업을 상점 화면 맨 위 레이어에 띄운다.
void UNF_BuildShopScreenWidget::ApplyCostWarningLayout()
{
	// 디자이너에서 팝업을 직접 배치했다면 배치는 WBP에 맡긴다.
	if (IsValid(CostWarningPopup) || !WidgetTree) return;
	if (!CostWarningPopupClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("BuildShop %s: CostWarningPopupClass가 비어 있어 코스트 초과 팝업을 만들지 않았습니다."), *GetName());
		return;
	}

	UCanvasPanel* Canvas = Cast<UCanvasPanel>(GetRootWidget());
	if (!Canvas)
	{
		UE_LOG(LogTemp, Warning, TEXT("BuildShop %s: 루트가 CanvasPanel이 아니어서 코스트 초과 팝업을 배치하지 않았습니다."), *GetName());
		return;
	}

	CostWarningPopup = WidgetTree->ConstructWidget<UNF_BuildCostWarningPopupWidget>(CostWarningPopupClass, TEXT("CostWarningPopup_Auto"));
	UCanvasPanelSlot* PopupSlot = CostWarningPopup ? Canvas->AddChildToCanvas(CostWarningPopup) : nullptr;
	if (!PopupSlot) return;

	// 내용 크기만큼, 지정한 화면 위치를 중심으로. 다른 위젯보다 위에 그린다.
	int32 TopZOrder = 0;
	for (UPanelSlot* ChildSlot : Canvas->GetSlots())
	{
		if (const UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(ChildSlot))
		{
			TopZOrder = FMath::Max(TopZOrder, CanvasSlot->GetZOrder());
		}
	}
	// 장착 현황 패널과 같은 Canvas에 있으면, 패널 윗변 바로 위(카탈로그와 패널 사이 빈 줄)에 가로 가운데로 둔다.
	const UCanvasPanelSlot* LoadoutSlot = IsValid(LoadoutPanel) ? Cast<UCanvasPanelSlot>(LoadoutPanel->Slot) : nullptr;
	if (bPlaceCostWarningAboveLoadout && LoadoutSlot && LoadoutSlot->Parent == Canvas)
	{
		const FAnchors PanelAnchors = LoadoutSlot->GetAnchors();
		const FMargin PanelOffsets = LoadoutSlot->GetOffsets();
		const bool bPanelStretchY = !FMath::IsNearlyEqual(PanelAnchors.Minimum.Y, PanelAnchors.Maximum.Y);
		// 세로 Stretch면 Top이 윗변 여백, 고정이면 Top이 위치(정렬 Y=0 기준)다.
		const float PanelTop = bPanelStretchY
			? PanelOffsets.Top
			: PanelOffsets.Top - LoadoutSlot->GetAlignment().Y * PanelOffsets.Bottom;

		const float CenterX = (PanelAnchors.Minimum.X + PanelAnchors.Maximum.X) * 0.5f;
		PopupSlot->SetAnchors(FAnchors(CenterX, PanelAnchors.Minimum.Y));
		PopupSlot->SetAlignment(FVector2D(0.5f, 1.f));
		PopupSlot->SetOffsets(FMargin(0.f, PanelTop - CostWarningPopupGap, 0.f, 0.f));
	}
	else
	{
		PopupSlot->SetAnchors(FAnchors(CostWarningPopupAnchor.X, CostWarningPopupAnchor.Y));
		PopupSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PopupSlot->SetOffsets(FMargin(0.f));
	}
	PopupSlot->SetAutoSize(true);
	PopupSlot->SetZOrder(TopZOrder + 100);
	CostWarningPopup->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
}

void UNF_BuildShopScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RequestApplyEntryHeight();
}

// @Owner: 황준현 | 2026-11-10. 카탈로그를 화면 위 CatalogHeightRatio까지로 줄이고 그 아래에 장착 현황 패널을 둔다.
void UNF_BuildShopScreenWidget::ApplyLoadoutLayout()
{
	UWidget* Catalog = GetWidgetFromName(CatalogWidgetName);
	MakeCatalogScrollable(Catalog);

	// 디자이너에서 패널을 직접 배치했다면 배치는 WBP에 맡긴다.
	if (!bAutoLayoutLoadout || IsValid(LoadoutPanel) || !WidgetTree) return;
	if (!LoadoutPanelClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("BuildShop %s: LoadoutPanelClass가 비어 있어 장착 현황 패널을 만들지 않았습니다."), *GetName());
		return;
	}

	UCanvasPanelSlot* CatalogSlot = nullptr;
	for (UWidget* Widget = Catalog; Widget; Widget = Widget->GetParent())
	{
		CatalogSlot = Cast<UCanvasPanelSlot>(Widget->Slot);
		if (CatalogSlot) break;
	}
	UCanvasPanel* Canvas = CatalogSlot ? Cast<UCanvasPanel>(CatalogSlot->Parent) : nullptr;
	if (!Canvas)
	{
		UE_LOG(LogTemp, Warning, TEXT("BuildShop %s: Canvas에 놓인 카탈로그 위젯 '%s'을 찾지 못해 장착 현황 패널을 배치하지 않았습니다."),
			*GetName(), *CatalogWidgetName.ToString());
		return;
	}

	const float Ratio = FMath::Clamp(CatalogHeightRatio, 0.2f, 0.95f);
	const FAnchors OldAnchors = CatalogSlot->GetAnchors();
	const FMargin OldOffsets = CatalogSlot->GetOffsets();
	const FVector2D OldAlignment = CatalogSlot->GetAlignment();

	// 세로: 기존 윗변은 유지하고 아랫변만 Ratio 지점에 붙인다(세로 Stretch로 전환).
	FAnchors CatalogAnchors = OldAnchors;
	FMargin CatalogOffsets = OldOffsets;
	if (FMath::IsNearlyEqual(OldAnchors.Minimum.Y, OldAnchors.Maximum.Y))
	{
		// 고정 크기 배치였다면 Top/Bottom은 위치/높이이므로 실제 윗변 좌표로 바꾼다.
		CatalogOffsets.Top = OldOffsets.Top - OldAlignment.Y * OldOffsets.Bottom;
	}
	CatalogAnchors.Minimum.Y = FMath::Min(OldAnchors.Minimum.Y, Ratio);
	CatalogAnchors.Maximum.Y = Ratio;
	CatalogOffsets.Bottom = 0.f;
	CatalogSlot->SetAnchors(CatalogAnchors);
	CatalogSlot->SetOffsets(CatalogOffsets);
	CatalogSlot->SetAlignment(FVector2D(OldAlignment.X, 0.f));

	LoadoutPanel = WidgetTree->ConstructWidget<UNF_BuildLoadoutPanelWidget>(LoadoutPanelClass, TEXT("LoadoutPanel_Auto"));
	UCanvasPanelSlot* PanelSlot = LoadoutPanel ? Canvas->AddChildToCanvas(LoadoutPanel) : nullptr;
	if (!PanelSlot) return;

	// 가로는 카탈로그와 같은 폭, 세로는 Ratio 지점부터 화면 아래까지.
	const bool bStretchX = !FMath::IsNearlyEqual(CatalogAnchors.Minimum.X, CatalogAnchors.Maximum.X);
	FMargin PanelOffsets;
	PanelOffsets.Left = CatalogOffsets.Left + LoadoutPanelPadding.Left;
	PanelOffsets.Right = bStretchX
		? CatalogOffsets.Right + LoadoutPanelPadding.Right
		: CatalogOffsets.Right - LoadoutPanelPadding.Left - LoadoutPanelPadding.Right;
	PanelOffsets.Top = LoadoutPanelPadding.Top;
	PanelOffsets.Bottom = LoadoutPanelPadding.Bottom;

	PanelSlot->SetAnchors(FAnchors(CatalogAnchors.Minimum.X, Ratio, CatalogAnchors.Maximum.X, 1.f));
	PanelSlot->SetOffsets(PanelOffsets);
	PanelSlot->SetAlignment(FVector2D(OldAlignment.X, 0.f));
	PanelSlot->SetZOrder(CatalogSlot->GetZOrder());
}

// @Owner: 황준현 | 2026-11-10. 카탈로그 각 열의 ScrollBox가 내용만큼 늘어나지 않고
// 남은 높이만 차지하게 해서, 넘치는 엔트리는 마우스 휠로 스크롤하도록 만든다.
void UNF_BuildShopScreenWidget::MakeCatalogScrollable(UWidget* CatalogRoot)
{
	if (!CatalogRoot) return;

	CatalogRoot->SetClipping(EWidgetClipping::ClipToBounds);

	TArray<UScrollBox*> ScrollBoxes;
	UWidgetTree::ForWidgetAndChildren(CatalogRoot, [&ScrollBoxes](UWidget* Widget)
	{
		if (UScrollBox* ScrollBox = Cast<UScrollBox>(Widget))
		{
			ScrollBoxes.Add(ScrollBox);
		}
	});

	for (UScrollBox* ScrollBox : ScrollBoxes)
	{
		ScrollBox->SetOrientation(Orient_Vertical);
		ScrollBox->SetScrollBarVisibility(ESlateVisibility::Visible);
		ScrollBox->SetAlwaysShowScrollbar(false);
		ScrollBox->SetClipping(EWidgetClipping::ClipToBounds);

		// ScrollBox에서 카탈로그 루트까지 올라가며 세로로 남은 공간을 채우도록 슬롯을 바꾼다.
		for (UWidget* Widget = ScrollBox; Widget && Widget != CatalogRoot; Widget = Widget->GetParent())
		{
			if (UVerticalBoxSlot* VSlot = Cast<UVerticalBoxSlot>(Widget->Slot))
			{
				VSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				VSlot->SetVerticalAlignment(VAlign_Fill);
			}
			else if (UHorizontalBoxSlot* HSlot = Cast<UHorizontalBoxSlot>(Widget->Slot))
			{
				HSlot->SetVerticalAlignment(VAlign_Fill);
			}
		}
	}
}

void UNF_BuildShopScreenWidget::RequestApplyEntryHeight()
{
	if (CatalogEntryHeight <= 0.f && !ItemTooltipClass && OverCostEntryColor == FLinearColor::White &&
		BuiltGroupLayouts.IsEmpty()) return;
	if (UWorld* World = GetWorld())
	{
		EntryHeightTimer = World->GetTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateUObject(this, &ThisClass::ApplyEntryHeight));
	}
}

void UNF_BuildShopScreenWidget::ApplyEntryHeight()
{
	// BP가 새로 만든 엔트리를 묶음으로 먼저 옮긴 뒤 높이·툴팁을 적용한다.
	DistributeGroupedEntries();
	ApplyEntryTooltips();
	if (CatalogEntryHeight <= 0.f || !WidgetTree) return;

	UWidget* CatalogRoot = GetWidgetFromName(CatalogWidgetName);
	if (!CatalogRoot)
	{
		CatalogRoot = GetRootWidget();
	}
	if (!CatalogRoot) return;

	UWidgetTree::ForWidgetAndChildren(CatalogRoot, [this](UWidget* Widget)
	{
		const UUserWidget* Entry = Cast<UUserWidget>(Widget);
		if (!Entry || Entry == LoadoutPanel) return;
		if (USizeBox* SizeBox = Cast<USizeBox>(Entry->GetWidgetFromName(CatalogEntrySizeBoxName)))
		{
			SizeBox->SetHeightOverride(CatalogEntryHeight);
		}
	});
}

// @Owner: 황준현 | 2026-11-12. 카탈로그 엔트리마다 아이템 툴팁을 붙인다.
// 엔트리 WBP는 C++ 부모가 없어서, 엔트리의 ItemData 변수를 이름으로 읽는다.
void UNF_BuildShopScreenWidget::ApplyEntryTooltips()
{
	if (!WidgetTree) return;

	UWidget* CatalogRoot = GetWidgetFromName(CatalogWidgetName);
	if (!CatalogRoot) return;

	TMap<TObjectPtr<UUserWidget>, TObjectPtr<UNF_BuildItemTooltipWidget>> Kept;
	UWidgetTree::ForWidgetAndChildren(CatalogRoot, [this, &Kept](UWidget* Widget)
	{
		UUserWidget* Entry = Cast<UUserWidget>(Widget);
		if (!Entry || Entry == LoadoutPanel) return;

		const FStructProperty* Prop = FindFProperty<FStructProperty>(Entry->GetClass(), CatalogEntryItemDataName);
		if (!Prop || Prop->Struct != FNF_BuildShopItemViewData::StaticStruct()) return;
		const FNF_BuildShopItemViewData* Item = Prop->ContainerPtrToValuePtr<FNF_BuildShopItemViewData>(Entry);
		if (!Item || Item->ItemId.IsNone()) return;

		// 코스트 상한을 넘는 항목은 고를 수 없는 색으로 표시한다(누를 수는 있고, 누르면 경고가 뜬다).
		Entry->SetColorAndOpacity(Item->bExceedsCostLimit ? OverCostEntryColor : FLinearColor::White);

		if (!ItemTooltipClass) return;
		TObjectPtr<UNF_BuildItemTooltipWidget> Tooltip = EntryTooltips.FindRef(Entry);
		if (!Tooltip)
		{
			Tooltip = CreateWidget<UNF_BuildItemTooltipWidget>(this, ItemTooltipClass);
		}
		if (!Tooltip) return;

		Tooltip->SetFromCatalogItem(*Item);
		Entry->SetToolTip(Tooltip);
		Kept.Add(Entry, Tooltip);
	});
	EntryTooltips = MoveTemp(Kept);
}

// @Owner: 황준현 | 2026-11-18. 카탈로그 열 안에 묶음(제목 + 스크롤 목록) 격자를 만든다.
// BP(SetCatalogItems)는 지금처럼 원래 목록(ScrollBox_Weapons 등)에 엔트리를 넣고, DistributeGroupedEntries가 묶음으로 옮긴다.
void UNF_BuildShopScreenWidget::BuildCatalogGroups()
{
	BuiltGroupLayouts.Reset();
	if (!WidgetTree) return;

	for (const FNF_BuildCatalogGroupLayout& Layout : CatalogGroupLayouts)
	{
		FBuiltGroupLayout& Built = BuiltGroupLayouts.AddDefaulted_GetRef();
		if (Layout.Groups.IsEmpty()) continue;

		UScrollBox* SourceList = Cast<UScrollBox>(GetWidgetFromName(Layout.ListName));
		UVerticalBox* Column = SourceList ? Cast<UVerticalBox>(SourceList->GetParent()) : nullptr;
		if (!Column)
		{
			UE_LOG(LogTemp, Warning, TEXT("BuildShop %s: VerticalBox 안의 '%s'를 찾지 못해 이 열을 나누지 않았습니다."),
				*GetName(), *Layout.ListName.ToString());
			continue;
		}

		// 묶음 제목은 그 열 제목과 같은 글꼴(한글 지원)을 쓴다.
		FSlateFontInfo LabelFont;
		for (UWidget* Child : Column->GetAllChildren())
		{
			if (const UTextBlock* Header = Cast<UTextBlock>(Child))
			{
				LabelFont = Header->GetFont();
				break;
			}
		}
		LabelFont.Size = GroupLabelSize;

		UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass());
		Grid->SetSlotPadding(GroupPadding);
		if (UVerticalBoxSlot* GridSlot = Column->AddChildToVerticalBox(Grid))
		{
			GridSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			GridSlot->SetHorizontalAlignment(HAlign_Fill);
			GridSlot->SetVerticalAlignment(VAlign_Fill);
		}

		const int32 Columns = FMath::Max(1, Layout.Columns);
		for (int32 Index = 0; Index < Layout.Groups.Num(); ++Index)
		{
			UVerticalBox* Group = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());

			UBorder* Header = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Header->SetBrushColor(GroupHeaderColor);
			Header->SetPadding(FMargin(6.f, 2.f));
			Header->SetHorizontalAlignment(HAlign_Center);
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Label->SetText(Layout.Groups[Index].Label);
			Label->SetFont(LabelFont);
			Header->SetContent(Label);
			Group->AddChildToVerticalBox(Header)->SetHorizontalAlignment(HAlign_Fill);

			UScrollBox* List = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
			List->SetOrientation(Orient_Vertical);
			List->SetScrollBarVisibility(ESlateVisibility::Visible);
			List->SetAlwaysShowScrollbar(false);
			List->SetClipping(EWidgetClipping::ClipToBounds);
			if (UVerticalBoxSlot* ListSlot = Group->AddChildToVerticalBox(List))
			{
				ListSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				ListSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
			}
			Built.GroupLists.Add(List);

			if (UUniformGridSlot* Cell = Grid->AddChildToUniformGrid(Group, Index / Columns, Index % Columns))
			{
				Cell->SetHorizontalAlignment(HAlign_Fill);
				Cell->SetVerticalAlignment(VAlign_Fill);
			}
		}

		// 원래 목록은 BP가 엔트리를 만드는 곳으로만 쓰고 화면에는 보이지 않게 한다.
		SourceList->SetVisibility(ESlateVisibility::Collapsed);
		Built.SourceList = SourceList;
	}
}

bool UNF_BuildShopScreenWidget::MatchesGroup(const FNF_BuildCatalogGroup& Group, const FNF_BuildShopItemViewData& Item)
{
	return (Item.WeaponType != ENF_WeaponType::None && Group.WeaponTypes.Contains(Item.WeaponType)) ||
		(Item.ArmorSlot != ENF_ArmorSlot::None && Group.ArmorSlots.Contains(Item.ArmorSlot));
}

void UNF_BuildShopScreenWidget::DistributeGroupedEntries()
{
	for (int32 LayoutIndex = 0; LayoutIndex < BuiltGroupLayouts.Num(); ++LayoutIndex)
	{
		const FBuiltGroupLayout& Built = BuiltGroupLayouts[LayoutIndex];
		UScrollBox* SourceList = Built.SourceList.Get();
		if (!SourceList || Built.GroupLists.IsEmpty() || !CatalogGroupLayouts.IsValidIndex(LayoutIndex)) continue;

		// BP는 갱신 때마다 원래 목록을 비우고 엔트리를 새로 만든다. 새 엔트리가 없으면 묶음은 그대로 둔다.
		const TArray<UWidget*> NewEntries = SourceList->GetAllChildren();
		if (NewEntries.IsEmpty()) continue;

		for (const TWeakObjectPtr<UScrollBox>& List : Built.GroupLists)
		{
			if (UScrollBox* GroupList = List.Get()) GroupList->ClearChildren();
		}

		const TArray<FNF_BuildCatalogGroup>& Groups = CatalogGroupLayouts[LayoutIndex].Groups;
		for (UWidget* Entry : NewEntries)
		{
			// 엔트리 WBP의 ItemData에서 무기 종류·방어구 부위를 읽는다(툴팁과 같은 방식).
			int32 GroupIndex = INDEX_NONE;
			if (const UUserWidget* EntryWidget = Cast<UUserWidget>(Entry))
			{
				const FStructProperty* Prop = FindFProperty<FStructProperty>(EntryWidget->GetClass(), CatalogEntryItemDataName);
				if (Prop && Prop->Struct == FNF_BuildShopItemViewData::StaticStruct())
				{
					const FNF_BuildShopItemViewData& Item = *Prop->ContainerPtrToValuePtr<FNF_BuildShopItemViewData>(EntryWidget);
					GroupIndex = Groups.IndexOfByPredicate([&Item](const FNF_BuildCatalogGroup& Group)
					{
						return MatchesGroup(Group, Item);
					});
				}
			}
			if (!Built.GroupLists.IsValidIndex(GroupIndex) || !Built.GroupLists[GroupIndex].IsValid())
			{
				GroupIndex = Built.GroupLists.Num() - 1;
			}
			UScrollBox* Target = Built.GroupLists[GroupIndex].Get();
			if (!Target) continue;

			// 원래 슬롯의 여백·정렬을 유지한 채 옮긴다.
			FMargin EntryPadding;
			EHorizontalAlignment HAlign = HAlign_Fill;
			if (const UScrollBoxSlot* OldSlot = Cast<UScrollBoxSlot>(Entry->Slot))
			{
				EntryPadding = OldSlot->GetPadding();
				HAlign = OldSlot->GetHorizontalAlignment();
			}
			Entry->RemoveFromParent();
			if (UScrollBoxSlot* NewSlot = Cast<UScrollBoxSlot>(Target->AddChild(Entry)))
			{
				NewSlot->SetPadding(EntryPadding);
				NewSlot->SetHorizontalAlignment(HAlign);
			}
		}
	}
}

FReply UNF_BuildShopScreenWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape && IsValid(ShopViewModel.Get()))
	{
		ShopViewModel->RequestClose();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
