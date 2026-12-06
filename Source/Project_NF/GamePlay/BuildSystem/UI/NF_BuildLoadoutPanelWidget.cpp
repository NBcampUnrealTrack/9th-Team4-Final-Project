// NF_BuildLoadoutPanelWidget.cpp

#include "GamePlay/BuildSystem/UI/NF_BuildLoadoutPanelWidget.h"

#include "GamePlay/BuildSystem/UI/NF_BuildLoadoutSlotWidget.h"
#include "UI/ViewModel/BuildShop/NF_BuildShopViewModel.h"
#include "UI/Data/NF_BuildShopSlotViewData.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "GamePlay/BuildSystem/UI/NF_BuildWidgetUtils.h"
#include "GamePlay/BuildSystem/UI/NF_BuildShopScreenWidget.h"
#include "Engine/Texture2D.h"
#include "Player/Data/NF_PlayerDataAsset.h"
#include "Player/State/NF_PlayerState.h"

namespace
{
	const TCHAR* const LoadoutSlotNames[] = {
		TEXT("Slot_Weapon"), TEXT("Slot_Head"), TEXT("Slot_Top"), TEXT("Slot_Bottom"),
		TEXT("Slot_Active1"), TEXT("Slot_Active2"), TEXT("Slot_Passive"), TEXT("Slot_Active3"), TEXT("Slot_Passive2")
	};

	// @Owner: 황준현 | 2026-11-23. LoadoutSlotNames 순서별 격자 위치(행, 열).
	// 왼쪽 열: 무기·머리·상의·하의, 오른쪽 열: 액티브1·액티브2·액티브3·패시브1·패시브2.
	const FIntPoint LoadoutSlotCells[] = {
		{0, 0}, {1, 0}, {2, 0}, {3, 0},
		{0, 1}, {1, 1}, {3, 1}, {2, 1}, {4, 1}
	};
	static_assert(UE_ARRAY_COUNT(LoadoutSlotNames) == UE_ARRAY_COUNT(LoadoutSlotCells));

	// 격자 안의 칸들을 위 위치로 옮긴다. 칸이 SizeBox 등에 감싸여 있으면 감싼 위젯의 셀을 옮긴다.
	void PlaceSlotsInColumns(UWidgetTree& Tree, UUniformGridPanel& Grid)
	{
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(LoadoutSlotNames); ++Index)
		{
			UWidget* Cell = Tree.FindWidget(LoadoutSlotNames[Index]);
			while (Cell && Cell->GetParent() && Cell->GetParent() != &Grid)
			{
				Cell = Cell->GetParent();
			}
			if (UUniformGridSlot* GridSlot = Cell ? Cast<UUniformGridSlot>(Cell->Slot) : nullptr)
			{
				GridSlot->SetRow(LoadoutSlotCells[Index].X);
				GridSlot->SetColumn(LoadoutSlotCells[Index].Y);
				GridSlot->SetHorizontalAlignment(HAlign_Fill);
				GridSlot->SetVerticalAlignment(VAlign_Fill);
			}
		}
	}
}

// 런타임 위젯 트리와 WBP 디자이너 트리 양쪽에서 쓴다. 새로 만든 위젯은 OutNewWidgets에 담는다.
bool UNF_BuildLoadoutPanelWidget::ArrangeSlotsInTree(UWidgetTree& Tree, FName ContainerName, int32 Columns,
	const FMargin& CellPadding, TArray<UWidget*>& OutNewWidgets)
{
	if (Columns <= 0) return false;

	UPanelWidget* Container = Cast<UPanelWidget>(Tree.FindWidget(ContainerName));
	UPanelWidget* Outer = Container ? Container->GetParent() : nullptr;
	if (!Outer) return false;

	// 칸 위젯이 SizeBox 등에 감싸여 있으면 그 감싼 위젯째로 옮긴다.
	TArray<UWidget*> Cells;
	for (const TCHAR* SlotName : LoadoutSlotNames)
	{
		UWidget* Cell = Tree.FindWidget(SlotName);
		while (Cell && Cell->GetParent() && Cell->GetParent() != Container)
		{
			Cell = Cell->GetParent();
		}
		if (Cell && Cell->GetParent() == Container)
		{
			Cells.AddUnique(Cell);
		}
	}
	if (Cells.IsEmpty()) return false;

	UUniformGridPanel* Grid = Tree.ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), TEXT("UniformGrid_Slots"));
	Grid->SetSlotPadding(CellPadding);
	// 원래 컨테이너가 있던 슬롯(여백·정렬)을 그대로 이어받는다.
	if (!NF_BuildWidgetUtils::ReplaceChild(Outer, Container, Grid)) return false;
	OutNewWidgets.Add(Grid);

	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		Cells[Index]->RemoveFromParent();
		if (UUniformGridSlot* Cell = Grid->AddChildToUniformGrid(Cells[Index], Index / Columns, Index % Columns))
		{
			Cell->SetHorizontalAlignment(HAlign_Fill);
			Cell->SetVerticalAlignment(VAlign_Fill);
		}
	}
	PlaceSlotsInColumns(Tree, *Grid);
	if (UVerticalBoxSlot* GridSlot = Cast<UVerticalBoxSlot>(Grid->Slot))
	{
		GridSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		GridSlot->SetHorizontalAlignment(HAlign_Fill);
		GridSlot->SetVerticalAlignment(VAlign_Fill);
	}
	return true;
}

UTextBlock* UNF_BuildLoadoutPanelWidget::AddTitleCostInTree(UWidgetTree& Tree, FName TitleName, TArray<UWidget*>& OutNewWidgets)
{
	if (UTextBlock* Existing = Cast<UTextBlock>(Tree.FindWidget(CostTextName)))
	{
		return Existing;
	}
	UTextBlock* Title = Cast<UTextBlock>(Tree.FindWidget(TitleName));
	UPanelWidget* Outer = Title ? Title->GetParent() : nullptr;
	if (!Outer) return nullptr;

	// 제목 자리에 [제목  코스트] 한 줄을 넣는다. 원래 슬롯(여백·정렬)은 그대로 이어받는다.
	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HorizontalBox_TitleRow"));
	if (!NF_BuildWidgetUtils::ReplaceChild(Outer, Title, Row)) return nullptr;
	OutNewWidgets.Add(Row);
	Row->AddChildToHorizontalBox(Title)->SetVerticalAlignment(VAlign_Center);

	UTextBlock* Cost = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), CostTextName);
	Cost->SetFont(Title->GetFont());
	Cost->SetText(FText::FromString(TEXT("0 / 0")));
	Cost->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.78f, 0.25f, 1.f)));
	if (UHorizontalBoxSlot* CostSlot = Row->AddChildToHorizontalBox(Cost))
	{
		CostSlot->SetVerticalAlignment(VAlign_Center);
		CostSlot->SetPadding(FMargin(16.f, 0.f, 0.f, 0.f));
	}
	OutNewWidgets.Add(Cost);
	return Cost;
}

void UNF_BuildLoadoutPanelWidget::ArrangeSlotsInGrid(int32 Columns, const FMargin& CellPadding)
{
	if (Columns <= 0 || !WidgetTree) return;
	// WBP에 이미 격자로 배치돼 있으면(디자이너에서 구워 둔 경우) 할 일이 없다.
	if (Slot_Weapon && Cast<UUniformGridPanel>(Slot_Weapon->GetParent())) return;
	// @Owner: 황준현 | 2026-12-03. 칸 묶음(SlotsContainerName)이 없으면 WBP 디자이너가 줄 배치를 직접 정한 것이므로 그대로 둔다.
	if (!WidgetTree->FindWidget(SlotsContainerName)) return;

	TArray<UWidget*> NewWidgets;
	if (!ArrangeSlotsInTree(*WidgetTree, SlotsContainerName, Columns, CellPadding, NewWidgets))
	{
		UE_LOG(LogTemp, Warning, TEXT("LoadoutPanel %s: '%s'를 찾지 못해 칸을 격자로 바꾸지 않았습니다."),
			*GetName(), *SlotsContainerName.ToString());
	}
}

void UNF_BuildLoadoutPanelWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// 기존 7칸 WBP에도 같은 슬롯 위젯 클래스로 추가 칸을 구성한다.
	if (WidgetTree && Slot_Passive)
	{
		UPanelWidget* Container = Cast<UPanelWidget>(WidgetTree->FindWidget(SlotsContainerName));
		if (!Container)
		{
			Container = Slot_Passive->GetParent();
			while (Container && !Container->IsA<UUniformGridPanel>()) Container = Container->GetParent();
		}
		auto AddMissingSlot = [&](TObjectPtr<UNF_BuildLoadoutSlotWidget>& SlotWidget, FName Name)
		{
			if (SlotWidget || !Container) return;
			SlotWidget = WidgetTree->ConstructWidget<UNF_BuildLoadoutSlotWidget>(Slot_Passive->GetClass(), Name);
			if (UUniformGridPanel* Grid = Cast<UUniformGridPanel>(Container))
			{
				int32 Columns = 1;
				int32 LastRow = 0;
				int32 LastColumn = 0;
				for (UWidget* Child : Grid->GetAllChildren())
				{
					if (const auto* Cell = Cast<UUniformGridSlot>(Child->Slot))
					{
						Columns = FMath::Max(Columns, Cell->GetColumn() + 1);
						if (Cell->GetRow() > LastRow || (Cell->GetRow() == LastRow && Cell->GetColumn() > LastColumn))
						{
							LastRow = Cell->GetRow();
							LastColumn = Cell->GetColumn();
						}
					}
				}
				const int32 Next = LastRow * Columns + LastColumn + 1;
				// 기존 칸과 같은 크기가 되도록 셀을 가득 채운다(기본값은 왼쪽 위 정렬이라 내용 크기로 줄어든다).
				if (UUniformGridSlot* Cell = Grid->AddChildToUniformGrid(SlotWidget, Next / Columns, Next % Columns))
				{
					Cell->SetHorizontalAlignment(HAlign_Fill);
					Cell->SetVerticalAlignment(VAlign_Fill);
				}
			}
			else
			{
				Container->AddChild(SlotWidget);
			}
		};
		AddMissingSlot(Slot_Active3, TEXT("Slot_Active3"));
		AddMissingSlot(Slot_Passive2, TEXT("Slot_Passive2"));

		// 장비는 왼쪽 열, 스킬은 오른쪽 열로 정렬한다.
		if (UUniformGridPanel* Grid = Cast<UUniformGridPanel>(Container))
		{
			PlaceSlotsInColumns(*WidgetTree, *Grid);
		}
	}

	// 디자이너에 코스트 글자(Text_Cost)를 둔 경우 그 위젯을 쓴다.
	if (!TitleText.IsEmpty() && WidgetTree)
	{
		if (UTextBlock* Title = Cast<UTextBlock>(WidgetTree->FindWidget(TitleWidgetName)))
		{
			Title->SetText(TitleText);
		}
	}
	if (Text_Cost)
	{
		CostText = Text_Cost;
	}
	const TArray<UNF_BuildLoadoutSlotWidget*, TInlineAllocator<9>> Slots = GetSlotWidgets();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (Slots[Index])
		{
			// 칸 클릭은 ViewModel로 바로 전달한다.
			Slots[Index]->OnClicked.AddUObject(this, &ThisClass::HandleSlotClicked);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("LoadoutPanel %s: '%s' 칸 위젯이 없습니다. NF_BuildLoadoutSlotWidget을 이 이름으로 배치하세요."),
				*GetName(), LoadoutSlotNames[Index]);
		}
	}
	Refresh();
}

void UNF_BuildLoadoutPanelWidget::NativeDestruct()
{
	UnbindViewModel();
	Super::NativeDestruct();
}

TArray<UNF_BuildLoadoutSlotWidget*, TInlineAllocator<9>> UNF_BuildLoadoutPanelWidget::GetSlotWidgets() const
{
	return {
		Slot_Weapon.Get(), Slot_Head.Get(), Slot_Top.Get(), Slot_Bottom.Get(),
		Slot_Active1.Get(), Slot_Active2.Get(), Slot_Passive.Get(), Slot_Active3.Get(), Slot_Passive2.Get()
	};
}

void UNF_BuildLoadoutPanelWidget::SetShopViewModel(UNF_BuildShopViewModel* InViewModel)
{
	if (ViewModel == InViewModel) return;

	UnbindViewModel();
	ViewModel = InViewModel;
	bHasShownOnce = false;

	if (IsValid(ViewModel))
	{
		const UE::FieldNotification::FFieldId Field = ViewModel->GetFieldNotificationDescriptor().GetField(
			ViewModel->GetClass(), TEXT("LoadoutSlots"));
		if (ensure(Field.IsValid()))
		{
			ViewModel->AddFieldValueChangedDelegate(Field,
				INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleLoadoutChanged));
		}
		for (const TCHAR* CostField : {TEXT("CurrentCost"), TEXT("MaxCost")})
		{
			const UE::FieldNotification::FFieldId Id = ViewModel->GetFieldNotificationDescriptor().GetField(
				ViewModel->GetClass(), CostField);
			if (Id.IsValid())
			{
				ViewModel->AddFieldValueChangedDelegate(Id,
					INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateWeakLambda(this,
						[this](UObject*, UE::FieldNotification::FFieldId) { RefreshCost(); }));
			}
		}
	}
	Refresh();
	RefreshCost();
}

void UNF_BuildLoadoutPanelWidget::ShowCostNextToTitle()
{
	if (CostText.IsValid() || !WidgetTree) return;

	TArray<UWidget*> NewWidgets;
	CostText = AddTitleCostInTree(*WidgetTree, TitleWidgetName, NewWidgets);
	if (!CostText.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("LoadoutPanel %s: 제목 '%s'를 찾지 못해 코스트를 표시하지 않았습니다."),
			*GetName(), *TitleWidgetName.ToString());
		return;
	}
	RefreshCost();
}

void UNF_BuildLoadoutPanelWidget::RefreshCost()
{
	UTextBlock* Cost = CostText.Get();
	if (!Cost) return;

	const int32 Current = IsValid(ViewModel) ? ViewModel->GetCurrentCost() : 0;
	const int32 Max = IsValid(ViewModel) ? ViewModel->GetMaxCost() : 0;
	Cost->SetText(FText::Format(CostFormat, FText::AsNumber(Current), FText::AsNumber(Max)));
	Cost->SetColorAndOpacity(FSlateColor(Max > 0 && Current > Max ? CostOverColor : CostColor));
}

void UNF_BuildLoadoutPanelWidget::UnbindViewModel()
{
	if (IsValid(ViewModel))
	{
		ViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
	ViewModel = nullptr;
}

void UNF_BuildLoadoutPanelWidget::HandleLoadoutChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
	Refresh();
}

void UNF_BuildLoadoutPanelWidget::Refresh()
{
	static const TArray<FNF_BuildShopSlotViewData> Empty;
	const TArray<FNF_BuildShopSlotViewData>& Data = IsValid(ViewModel) ? ViewModel->GetLoadoutSlots() : Empty;

	// 상점을 처음 열었을 때는 강조하지 않고, 이후 변경분만 깜빡인다.
	const bool bAnimate = bHasShownOnce;

	// @Owner: 황준현 | 2026-12-06. 레벨로 열리는 칸(액티브 3, 패시브 2)에 해금 레벨을 넘긴다.
	// 실제 해금 판정(NF_PlayerLevelAttribute)과 같은 플레이어 데이터 값을 읽어 표시가 어긋나지 않게 한다.
	if (const ANF_PlayerState* PlayerState = GetOwningPlayerState<ANF_PlayerState>())
	{
		if (const UNF_PlayerDataAsset* PlayerData = PlayerState->NF_PlayerDataAsset)
		{
			if (Slot_Active3) Slot_Active3->SetUnlockLevel(PlayerData->ActiveSkillC_Limit);
			if (Slot_Passive2) Slot_Passive2->SetUnlockLevel(PlayerData->PassiveSkillB_Limit);
		}
	}

	const TArray<UNF_BuildLoadoutSlotWidget*, TInlineAllocator<9>> Slots = GetSlotWidgets();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (Slots[Index])
		{
			FNF_BuildShopSlotViewData SlotData = Data.IsValidIndex(Index) ? Data[Index] : FNF_BuildShopSlotViewData();
			if (!SlotData.Icon)
			{
				SlotData.Icon = FindCatalogIcon(SlotData);
			}
			Slots[Index]->SetSlotData(SlotData, bAnimate);
		}
	}
	bHasShownOnce = Data.Num() > 0;
}

void UNF_BuildLoadoutPanelWidget::SetCatalogIcons(const TArray<FNF_BuildCatalogGroupLayout>& Layouts)
{
	WeaponTypeIcons.Reset();
	ArmorSlotIcons.Reset();
	for (const FNF_BuildCatalogGroupLayout& Layout : Layouts)
	{
		for (const FNF_BuildCatalogGroup& Group : Layout.Groups)
		{
			UTexture2D* Texture = Cast<UTexture2D>(Group.Icon.GetResourceObject());
			if (!Texture) continue;
			for (const ENF_WeaponType Type : Group.WeaponTypes)
			{
				WeaponTypeIcons.FindOrAdd(Type, Texture);
			}
			for (const ENF_ArmorSlot ArmorSlot : Group.ArmorSlots)
			{
				ArmorSlotIcons.FindOrAdd(ArmorSlot, Texture);
			}
		}
	}
	Refresh();
}

UTexture2D* UNF_BuildLoadoutPanelWidget::FindCatalogIcon(const FNF_BuildShopSlotViewData& SlotData) const
{
	const FNF_BuildShopItemViewData* Item = nullptr;
	if (IsValid(ViewModel) && !SlotData.ItemId.IsNone())
	{
		Item = ViewModel->GetCatalogItems().FindByPredicate(
			[&SlotData](const FNF_BuildShopItemViewData& Row) { return Row.ItemId == SlotData.ItemId; });
	}

	if (SlotData.ItemType == ENF_ItemType::Weapon)
	{
		// 무기 칸은 장착한 총의 종류에 맞는 실루엣을 쓴다. 비어 있으면 종류를 알 수 없어 그림이 없다.
		const TObjectPtr<UTexture2D>* Found = Item ? WeaponTypeIcons.Find(Item->WeaponType) : nullptr;
		return Found ? Found->Get() : nullptr;
	}
	if (SlotData.ItemType == ENF_ItemType::Armor)
	{
		// 방어구 칸은 부위가 정해져 있어 빈 칸에도 부위 그림을 흐리게 띄운다. (0=머리, 1=상의, 2=하의)
		static const ENF_ArmorSlot ArmorBySlotIndex[] = {
			ENF_ArmorSlot::HeadArmor, ENF_ArmorSlot::BodyArmor, ENF_ArmorSlot::LegArmor};
		ENF_ArmorSlot ArmorSlot = Item ? Item->ArmorSlot : ENF_ArmorSlot::None;
		if (ArmorSlot == ENF_ArmorSlot::None && SlotData.SlotIndex >= 0 && SlotData.SlotIndex < UE_ARRAY_COUNT(ArmorBySlotIndex))
		{
			ArmorSlot = ArmorBySlotIndex[SlotData.SlotIndex];
		}
		const TObjectPtr<UTexture2D>* Found = ArmorSlotIcons.Find(ArmorSlot);
		return Found ? Found->Get() : nullptr;
	}
	return nullptr;
}

void UNF_BuildLoadoutPanelWidget::HandleSlotClicked(UNF_BuildLoadoutSlotWidget* ClickedSlot)
{
	if (!IsValid(ViewModel)) return;

	const int32 Index = GetSlotWidgets().IndexOfByKey(ClickedSlot);
	if (Index != INDEX_NONE)
	{
		ViewModel->ClickLoadoutSlot(Index);
	}
}
