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
#include "Components/SizeBoxSlot.h"
#include "Components/Image.h"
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
#include "GamePlay/BuildSystem/UI/NF_BuildShopTabButtonWidget.h"
#include "GamePlay/BuildSystem/UI/NF_BuildShopTabWidget.h"
#include "Player/Data/NF_PlayerActionDelegateSubsystem.h"
#include "Player/Data/NF_PlayerActionType.h"
#include "Components/HorizontalBox.h"
#include "Components/Spacer.h"
#include "Components/WidgetSwitcher.h"
#include "Components/WidgetSwitcherSlot.h"
#include "Components/ButtonSlot.h"
#include "GamePlay/BuildSystem/UI/NF_BuildActiveSlotSelectWidget.h"
#include "Core/Audio/NF_AudioSubsystem.h"
#include "Sound/SoundBase.h"
#include "GamePlay/BuildSystem/UI/NF_BuildWidgetUtils.h"

UNF_BuildShopScreenWidget::UNF_BuildShopScreenWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 기본 묶음. WBP Class Defaults에서 바꿀 수 있다.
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

	// 탭 화면은 가로가 넓으므로 종류·부위별 묶음을 한 줄로 나란히 놓는다.
	FNF_BuildCatalogGroupLayout& Weapons = AddLayout(TEXT("ScrollBox_Weapons"), 5);
	AddGroup(Weapons, TEXT("권총"), {ENF_WeaponType::Pistol}, {});
	AddGroup(Weapons, TEXT("기관단총"), {ENF_WeaponType::SMG}, {});
	AddGroup(Weapons, TEXT("돌격소총"), {ENF_WeaponType::AR}, {});
	AddGroup(Weapons, TEXT("저격총"), {ENF_WeaponType::SR}, {});
	AddGroup(Weapons, TEXT("산탄총"), {ENF_WeaponType::SG}, {});

	FNF_BuildCatalogGroupLayout& Armor = AddLayout(TEXT("ScrollBox_Armor"), 3);
	AddGroup(Armor, TEXT("머리"), {}, {ENF_ArmorSlot::HeadArmor});
	AddGroup(Armor, TEXT("상의"), {}, {ENF_ArmorSlot::BodyArmor});
	AddGroup(Armor, TEXT("하의"), {}, {ENF_ArmorSlot::LegArmor});

	// @Owner: 황준현 | 2026-11-30. 스킬 열을 기획서 분류대로 나눈다. 분류는 원본 스킬 DA의 SkillCategory를 따른다.
	// 액티브: 공격기 / 유틸기 / 탐색기 / 이동기, 패시브: 공격형 / 유틸형.
	// 목록 이름을 정해 두어 WBP 디자이너에 구운 묶음을 그대로 쓴다.
	auto AddSkillGroup = [](FNF_BuildCatalogGroupLayout& Layout, const TCHAR* Label,
		std::initializer_list<ENF_SkillCategory> Categories, const TCHAR* ListName)
	{
		FNF_BuildCatalogGroup& Group = Layout.Groups.AddDefaulted_GetRef();
		Group.Label = FText::FromString(Label);
		Group.SkillCategories = Categories;
		Group.GroupListName = ListName;
	};
	{
		FNF_BuildCatalogGroupLayout& Active = AddLayout(TEXT("ScrollBox_Active"), 4);
		AddSkillGroup(Active, TEXT("공격기"), {ENF_SkillCategory::Attack}, TEXT("ScrollBox_ActiveAttack"));
		AddSkillGroup(Active, TEXT("유틸기"), {ENF_SkillCategory::Utility}, TEXT("ScrollBox_ActiveUtility"));
		AddSkillGroup(Active, TEXT("탐색기"), {ENF_SkillCategory::Search}, TEXT("ScrollBox_ActiveSearch"));
		AddSkillGroup(Active, TEXT("이동기"), {ENF_SkillCategory::Movement}, TEXT("ScrollBox_ActiveMovement"));
	}
	{
		FNF_BuildCatalogGroupLayout& Passive = AddLayout(TEXT("ScrollBox_Passive"), 2);
		AddSkillGroup(Passive, TEXT("공격형"), {ENF_SkillCategory::Attack}, TEXT("ScrollBox_PassiveAttack"));
		AddSkillGroup(Passive, TEXT("유틸형"), {ENF_SkillCategory::Utility, ENF_SkillCategory::Movement, ENF_SkillCategory::Search},
			TEXT("ScrollBox_PassiveUtility"));
	}

	// 스킬 탭은 원래 있던 액티브/패시브 두 열을 나란히 보여 준다.
	auto AddTab = [this](const TCHAR* Label, std::initializer_list<FName> ListNames)
	{
		FNF_BuildShopCategoryTab& Tab = CategoryTabs.AddDefaulted_GetRef();
		Tab.Label = FText::FromString(Label);
		Tab.ListNames = ListNames;
	};
	AddTab(TEXT("무기"), {TEXT("ScrollBox_Weapons")});
	AddTab(TEXT("장비"), {TEXT("ScrollBox_Armor")});
	AddTab(TEXT("스킬"), {TEXT("ScrollBox_Active"), TEXT("ScrollBox_Passive")});
}

bool UNF_BuildShopScreenWidget::SetShopViewModel(UNF_BuildShopViewModel* InViewModel)
{
	// 이전 ViewModel에 걸어 둔 카탈로그 변경 알림과 패널 연결을 먼저 정리한다.
	if (IsValid(ShopViewModel))
	{
		ShopViewModel->RemoveAllFieldValueChangedDelegates(this);
		ShopViewModel->OnBuildApplied.Remove(BuildAppliedHandle);
	}
	BuildAppliedHandle.Reset();
	if (IsValid(LoadoutPanel))
	{
		LoadoutPanel->SetShopViewModel(nullptr);
	}
	if (IsValid(CostWarningPopup))
	{
		CostWarningPopup->SetShopViewModel(nullptr);
	}
	if (UNF_BuildActiveSlotSelectWidget* SlotSelect = Cast<UNF_BuildActiveSlotSelectWidget>(GetWidgetFromName(SlotSelectPopupName)))
	{
		SlotSelect->SetShopViewModel(nullptr);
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
		// 액티브 스킬 칸 선택 팝업에 지금 칸마다 들어 있는 스킬 아이콘을 보여 준다.
		if (UNF_BuildActiveSlotSelectWidget* SlotSelect = Cast<UNF_BuildActiveSlotSelectWidget>(GetWidgetFromName(SlotSelectPopupName)))
		{
			SlotSelect->SetShopViewModel(InViewModel);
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

		// 적용이 서버에서 성공으로 확정됐을 때만 효과음을 낸다. 비활성 버튼은 클릭되지 않으므로 소리도 없다.
		BuildAppliedHandle = InViewModel->OnBuildApplied.AddUObject(this, &ThisClass::HandleBuildApplied);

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

void UNF_BuildShopScreenWidget::HandleBuildApplied()
{
	if (!ApplySuccessSound)
	{
		return;
	}
	// 오디오 서브시스템을 거쳐야 옵션의 SFX/마스터 볼륨이 적용된다.
	if (UNF_AudioSubsystem* Audio = UNF_AudioSubsystem::Get(this))
	{
		Audio->PlaySFX(ApplySuccessSound, ApplySuccessVolume, ApplySuccessPitch);
	}
}

void UNF_BuildShopScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (IsValid(WidgetSwitcher_Categories))
	{
		// WBP 디자이너에 탭 배치를 구워 둔 경우: 위젯은 이미 제자리에 있으니 연결만 한다.
		FinishTabbedLayout(WidgetSwitcher_Categories);
	}
	else if (!bUseCategoryTabs || !BuildTabbedLayout())
	{
		ApplyLoadoutLayout();
	}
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

	// 화면 크기에 맞춰 비율 그대로 줄고 늘어나는 캔버스(ScaleBox 안)가 있으면 팝업도 그 안에 둔다.
	UCanvasPanel* Canvas = Cast<UCanvasPanel>(GetWidgetFromName(ScaledCanvasName));
	if (!Canvas)
	{
		Canvas = Cast<UCanvasPanel>(GetRootWidget());
	}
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
	
	//추가: 상점이 열려 있는 동안 컨트롤러의 키 신호를 받는다(매크로)
	NF_BINDING_FUNCTION_TO_PLAYER_DELEGATE(OnPlayerBindingSkill, OnPlayerBindingSkill);
}

//추가: 상점이 닫힐 때 바인딩 해제
void UNF_BuildShopScreenWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		if (UNF_PlayerActionDelegateSubsystem* Subsystem = 
			World->GetSubsystem<UNF_PlayerActionDelegateSubsystem>())
		{
			Subsystem->OnPlayerBindingSkill.RemoveAll(this);
		}
	}
	Super::NativeDestruct();
}

//추가: 포커스가 뷰포트에 있어서 ESC가 NativeOnPreviewKeyDown에 안 왔을 때 여기서 같은 처리를 한다
void UNF_BuildShopScreenWidget::OnPlayerBindingSkill(APlayerController* SendController, ENF_PlayerActionType PlayerActionType)
{
	if (SendController != GetOwningPlayer()) return;
	if (PlayerActionType != ENF_PlayerActionType::OpenOption) return;
	if (IsValid(ShopViewModel.Get()) == false) return;
	
	//칸 선택 팝업이 떠 있으면 팝업만 취소, 없으면 상점 닫기 (NativeOnPreviewKeyDown의 ESC와 동일)
	if (ShopViewModel->CancelPendingSkillSlot() == false)
	{
		ShopViewModel->RequestClose();
	}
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
		BuiltGroupLayouts.IsEmpty() && !bApplyEntryStyles) return;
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
		// 가로 줄(bRowLayout)에 놓인 카드는 DistributeGroupedEntries가 크기를 정했으므로 건드리지 않는다.
		if (const UScrollBox* Parent = Cast<UScrollBox>(Entry->GetParent()))
		{
			if (Parent->GetOrientation() == Orient_Horizontal) return;
		}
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

		// @Owner: 황준현 | 2026-12-01. 종류·선택 여부에 맞는 버튼 스타일(카드/줄 텍스처)을 넣는다.
		if (bApplyEntryStyles && Entry->WidgetTree)
		{
			if (const FNF_BuildEntryStyle* Style = EntryStyles.Find(Item->ItemType))
			{
				UButton* EntryButton = nullptr;
				Entry->WidgetTree->ForEachWidget([&EntryButton](UWidget* Child)
				{
					if (!EntryButton)
					{
						EntryButton = Cast<UButton>(Child);
					}
				});
				if (EntryButton)
				{
					EntryButton->SetStyle(Item->bIsSelected ? Style->Selected : Style->Default);
				}
			}
		}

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

FName UNF_BuildShopScreenWidget::GetGroupListName(const FNF_BuildCatalogGroupLayout& Layout, int32 GroupIndex)
{
	if (Layout.Groups.IsValidIndex(GroupIndex) && !Layout.Groups[GroupIndex].GroupListName.IsNone())
	{
		return Layout.Groups[GroupIndex].GroupListName;
	}
	return FName(*FString::Printf(TEXT("%s_Group%d"), *Layout.ListName.ToString(), GroupIndex));
}

// @Owner: 황준현 | 2026-11-18. 카탈로그 열 안에 묶음(제목 + 스크롤 목록) 격자를 만든다.
// 2026-11-30: 런타임과 WBP 디자이너 굽기(에디터 도구)에서 같이 쓰도록 위젯 트리를 받게 바꿨다.
bool UNF_BuildShopScreenWidget::BuildCatalogGroupsInTree(UWidgetTree& Tree, const FNF_BuildCatalogGroupLayout& Layout,
	TArray<UWidget*>& OutNewWidgets) const
{
	if (Layout.Groups.IsEmpty() || Tree.FindWidget(GetGroupListName(Layout, 0))) return false;

	UScrollBox* SourceList = Cast<UScrollBox>(Tree.FindWidget(Layout.ListName));
	UVerticalBox* Column = SourceList ? Cast<UVerticalBox>(SourceList->GetParent()) : nullptr;
	if (!Column) return false;

	auto Construct = [&Tree, &OutNewWidgets](UClass* Class, const FString& Name) -> UWidget*
	{
		UWidget* Widget = Tree.ConstructWidget<UWidget>(Class, FName(*Name));
		OutNewWidgets.Add(Widget);
		return Widget;
	};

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
	if (Layout.bRowLayout)
	{
		BuildCatalogRowsInTree(Tree, Layout, Column, LabelFont, OutNewWidgets);
		SourceList->SetVisibility(ESlateVisibility::Collapsed);
		return true;
	}
	LabelFont.Size = GroupLabelSize;

	const FString Base = Layout.ListName.ToString();
	UUniformGridPanel* Grid = Cast<UUniformGridPanel>(Construct(UUniformGridPanel::StaticClass(), TEXT("UniformGrid_") + Base));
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
		const FString ListName = GetGroupListName(Layout, Index).ToString();
		UVerticalBox* Group = Cast<UVerticalBox>(Construct(UVerticalBox::StaticClass(), TEXT("VerticalBox_") + ListName));

		UBorder* Header = Cast<UBorder>(Construct(UBorder::StaticClass(), TEXT("Border_") + ListName));
		Header->SetBrushColor(GroupHeaderColor);
		Header->SetPadding(FMargin(6.f, 2.f));
		Header->SetHorizontalAlignment(HAlign_Center);
		UTextBlock* Label = Cast<UTextBlock>(Construct(UTextBlock::StaticClass(), TEXT("Text_") + ListName));
		Label->SetText(Layout.Groups[Index].Label);
		Label->SetFont(LabelFont);
		Header->SetContent(Label);
		Group->AddChildToVerticalBox(Header)->SetHorizontalAlignment(HAlign_Fill);

		UScrollBox* List = Cast<UScrollBox>(Construct(UScrollBox::StaticClass(), ListName));
		List->SetOrientation(Orient_Vertical);
		List->SetScrollBarVisibility(ESlateVisibility::Visible);
		List->SetAlwaysShowScrollbar(false);
		List->SetClipping(EWidgetClipping::ClipToBounds);
		if (UVerticalBoxSlot* ListSlot = Group->AddChildToVerticalBox(List))
		{
			ListSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			ListSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
		}

		if (UUniformGridSlot* Cell = Grid->AddChildToUniformGrid(Group, Index / Columns, Index % Columns))
		{
			Cell->SetHorizontalAlignment(HAlign_Fill);
			Cell->SetVerticalAlignment(VAlign_Fill);
		}
	}

	// 원래 목록은 BP가 엔트리를 만드는 곳으로만 쓰고 화면에는 보이지 않게 한다.
	SourceList->SetVisibility(ESlateVisibility::Collapsed);
	return true;
}

// @Owner: 황준현 | 2026-12-02. 묶음마다 한 줄: Border(줄 배경) > HorizontalBox[머리글(그림 + 이름) | 구분선 | 가로 ScrollBox].
// 가로 ScrollBox 이름은 격자 배치와 같은 GetGroupListName이라 DistributeGroupedEntries가 그대로 엔트리를 옮긴다.
void UNF_BuildShopScreenWidget::BuildCatalogRowsInTree(UWidgetTree& Tree, const FNF_BuildCatalogGroupLayout& Layout,
	UVerticalBox* Column, const FSlateFontInfo& BaseFont, TArray<UWidget*>& OutNewWidgets) const
{
	auto Construct = [&Tree, &OutNewWidgets](UClass* Class, const FString& Name) -> UWidget*
	{
		UWidget* Widget = Tree.ConstructWidget<UWidget>(Class, FName(*Name));
		OutNewWidgets.Add(Widget);
		return Widget;
	};

	FSlateFontInfo LabelFont = BaseFont;
	LabelFont.Size = Layout.RowLabelSize;

	// 줄이 많아도 열 안에서 위아래로 스크롤되게 한다.
	const FString Base = Layout.ListName.ToString();
	UScrollBox* Rows = Cast<UScrollBox>(Construct(UScrollBox::StaticClass(), TEXT("ScrollBox_Rows_") + Base));
	Rows->SetOrientation(Orient_Vertical);
	Rows->SetScrollBarVisibility(ESlateVisibility::Visible);
	Rows->SetAlwaysShowScrollbar(false);
	if (UVerticalBoxSlot* RowsSlot = Column->AddChildToVerticalBox(Rows))
	{
		RowsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		RowsSlot->SetHorizontalAlignment(HAlign_Fill);
		RowsSlot->SetVerticalAlignment(VAlign_Fill);
	}

	for (int32 Index = 0; Index < Layout.Groups.Num(); ++Index)
	{
		const FNF_BuildCatalogGroup& Group = Layout.Groups[Index];
		const FString ListName = GetGroupListName(Layout, Index).ToString();

		UBorder* Row = Cast<UBorder>(Construct(UBorder::StaticClass(), TEXT("Border_") + ListName));
		Row->SetBrush(Layout.RowBackground);
		Row->SetPadding(Layout.RowPadding);
		if (UScrollBoxSlot* RowSlot = Cast<UScrollBoxSlot>(Rows->AddChild(Row)))
		{
			RowSlot->SetHorizontalAlignment(HAlign_Fill);
			RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, Index + 1 < Layout.Groups.Num() ? Layout.RowGap : 0.f));
		}

		UHorizontalBox* Line = Cast<UHorizontalBox>(Construct(UHorizontalBox::StaticClass(), TEXT("HorizontalBox_") + ListName));
		Row->SetContent(Line);

		// 머리글: 고정 폭 안에 [그림 칸 | 이름].
		USizeBox* HeaderBox = Cast<USizeBox>(Construct(USizeBox::StaticClass(), TEXT("SizeBox_Header_") + ListName));
		if (Layout.RowHeaderWidth > 0.f)
		{
			HeaderBox->SetWidthOverride(Layout.RowHeaderWidth);
		}
		if (UHorizontalBoxSlot* HeaderSlot = Line->AddChildToHorizontalBox(HeaderBox))
		{
			HeaderSlot->SetVerticalAlignment(VAlign_Center);
		}
		UHorizontalBox* Header = Cast<UHorizontalBox>(Construct(UHorizontalBox::StaticClass(), TEXT("HorizontalBox_Header_") + ListName));
		HeaderBox->SetContent(Header);

		if (Group.Icon.GetResourceObject())
		{
			USizeBox* IconBox = Cast<USizeBox>(Construct(USizeBox::StaticClass(), TEXT("SizeBox_Icon_") + ListName));
			if (Layout.RowIconWidth > 0.f)
			{
				IconBox->SetWidthOverride(Layout.RowIconWidth);
			}
			UImage* Icon = Cast<UImage>(Construct(UImage::StaticClass(), TEXT("Image_Icon_") + ListName));
			Icon->SetBrush(Group.Icon);
			Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
			IconBox->SetContent(Icon);
			if (USizeBoxSlot* IconSlot = Cast<USizeBoxSlot>(Icon->Slot))
			{
				IconSlot->SetHorizontalAlignment(HAlign_Center);
				IconSlot->SetVerticalAlignment(VAlign_Center);
			}
			if (UHorizontalBoxSlot* IconBoxSlot = Header->AddChildToHorizontalBox(IconBox))
			{
				IconBoxSlot->SetVerticalAlignment(VAlign_Center);
				IconBoxSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
			}
		}

		UTextBlock* Label = Cast<UTextBlock>(Construct(UTextBlock::StaticClass(), TEXT("Text_") + ListName));
		Label->SetText(Group.Label);
		Label->SetFont(LabelFont);
		if (UHorizontalBoxSlot* LabelSlot = Header->AddChildToHorizontalBox(Label))
		{
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}

		if (Layout.RowDivider.GetResourceObject())
		{
			UImage* Divider = Cast<UImage>(Construct(UImage::StaticClass(), TEXT("Image_Divider_") + ListName));
			Divider->SetBrush(Layout.RowDivider);
			Divider->SetVisibility(ESlateVisibility::HitTestInvisible);
			if (UHorizontalBoxSlot* DividerSlot = Line->AddChildToHorizontalBox(Divider))
			{
				DividerSlot->SetVerticalAlignment(VAlign_Center);
				DividerSlot->SetPadding(FMargin(8.f, 0.f, 20.f, 0.f));
			}
		}

		// 엔트리가 가로로 놓이는 목록. 넘치면 가로로 스크롤된다.
		UScrollBox* List = Cast<UScrollBox>(Construct(UScrollBox::StaticClass(), ListName));
		List->SetOrientation(Orient_Horizontal);
		List->SetScrollBarVisibility(ESlateVisibility::Collapsed);
		List->SetClipping(EWidgetClipping::ClipToBounds);
		if (UHorizontalBoxSlot* ListSlot = Line->AddChildToHorizontalBox(List))
		{
			ListSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			ListSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
}

// BP(SetCatalogItems)는 지금처럼 원래 목록(ScrollBox_Weapons 등)에 엔트리를 넣고, DistributeGroupedEntries가 묶음으로 옮긴다.
// WBP 디자이너에 묶음을 구워 두었으면 그 목록을 그대로 쓰고, 없으면 런타임에 만든다.
void UNF_BuildShopScreenWidget::BuildCatalogGroups()
{
	BuiltGroupLayouts.Reset();
	if (!WidgetTree) return;

	for (const FNF_BuildCatalogGroupLayout& Layout : CatalogGroupLayouts)
	{
		FBuiltGroupLayout& Built = BuiltGroupLayouts.AddDefaulted_GetRef();
		if (Layout.Groups.IsEmpty()) continue;

		UScrollBox* SourceList = Cast<UScrollBox>(GetWidgetFromName(Layout.ListName));
		if (!SourceList || !Cast<UVerticalBox>(SourceList->GetParent()))
		{
			UE_LOG(LogTemp, Warning, TEXT("BuildShop %s: VerticalBox 안의 '%s'를 찾지 못해 이 열을 나누지 않았습니다."),
				*GetName(), *Layout.ListName.ToString());
			continue;
		}

		TArray<UWidget*> NewWidgets;
		BuildCatalogGroupsInTree(*WidgetTree, Layout, NewWidgets);

		for (int32 Index = 0; Index < Layout.Groups.Num(); ++Index)
		{
			Built.GroupLists.Add(Cast<UScrollBox>(GetWidgetFromName(GetGroupListName(Layout, Index))));
		}
		SourceList->SetVisibility(ESlateVisibility::Collapsed);
		Built.SourceList = SourceList;
	}
}

bool UNF_BuildShopScreenWidget::MatchesGroup(const FNF_BuildCatalogGroup& Group, const FNF_BuildShopItemViewData& Item)
{
	const bool bIsSkill = Item.ItemType == ENF_ItemType::ActiveSkill || Item.ItemType == ENF_ItemType::PassiveSkill;
	return (Item.WeaponType != ENF_WeaponType::None && Group.WeaponTypes.Contains(Item.WeaponType)) ||
		(Item.ArmorSlot != ENF_ArmorSlot::None && Group.ArmorSlots.Contains(Item.ArmorSlot)) ||
		(bIsSkill && Group.SkillCategories.Contains(Item.SkillCategory));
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
			const FNF_BuildCatalogGroupLayout& Layout = CatalogGroupLayouts[LayoutIndex];
			if (UScrollBoxSlot* NewSlot = Cast<UScrollBoxSlot>(Target->AddChild(Entry)))
			{
				if (Layout.bRowLayout)
				{
					// @Owner: 황준현 | 2026-12-02. 줄 배치: 카드를 가로로 간격을 두고 놓고, 카드 크기를 맞춘다.
					NewSlot->SetPadding(FMargin(0.f, 0.f, Layout.RowEntryGap, 0.f));
					NewSlot->SetVerticalAlignment(VAlign_Center);
				}
				else
				{
					NewSlot->SetPadding(EntryPadding);
					NewSlot->SetHorizontalAlignment(HAlign);
				}
			}
			if (Layout.bRowLayout)
			{
				if (const UUserWidget* EntryWidget = Cast<UUserWidget>(Entry))
				{
					if (USizeBox* SizeBox = Cast<USizeBox>(EntryWidget->GetWidgetFromName(CatalogEntrySizeBoxName)))
					{
						if (Layout.RowEntrySize.X > 0.f) SizeBox->SetWidthOverride(Layout.RowEntrySize.X);
						if (Layout.RowEntrySize.Y > 0.f) SizeBox->SetHeightOverride(Layout.RowEntrySize.Y);
					}
				}
			}
		}
	}
}

namespace
{
	FSlateChildSize MakeFillSize(float Weight)
	{
		FSlateChildSize Size(ESlateSizeRule::Fill);
		Size.Value = Weight;
		return Size;
	}
}

namespace
{
	template <typename WidgetT>
	WidgetT* ConstructNamed(UWidgetTree& Tree, TArray<UWidget*>& OutNewWidgets, const FString& Name,
		TSubclassOf<WidgetT> WidgetClass = WidgetT::StaticClass())
	{
		WidgetT* Widget = Tree.ConstructWidget<WidgetT>(WidgetClass, FName(*Name));
		if (Widget)
		{
			OutNewWidgets.Add(Widget);
		}
		return Widget;
	}

	UWidget* DetachFromTree(UWidgetTree& Tree, FName WidgetName)
	{
		UWidget* Widget = WidgetName.IsNone() ? nullptr : Tree.FindWidget(WidgetName);
		if (Widget)
		{
			Widget->RemoveFromParent();
		}
		return Widget;
	}

	FString TabButtonName(int32 Index) { return FString::Printf(TEXT("BTN_Tab_%d"), Index); }
	FString TabLabelName(int32 Index) { return FString::Printf(TEXT("Text_Tab_%d"), Index); }
	FString TabWrapperName(int32 Index) { return FString::Printf(TEXT("SizeBox_Tab_%d"), Index); }
	FString TabWidgetName(int32 Index) { return FString::Printf(TEXT("Tab_%d"), Index); }
}

bool UNF_BuildShopScreenWidget::ReplaceTabButtonsInTree(UWidgetTree& Tree, TSubclassOf<UNF_BuildShopTabWidget> TabClass,
	TArray<UWidget*>& OutNewWidgets) const
{
	if (!TabClass) return false;

	bool bReplaced = false;
	for (int32 TabIndex = 0; TabIndex < CategoryTabs.Num(); ++TabIndex)
	{
		if (Tree.FindWidget(FName(*TabWidgetName(TabIndex)))) continue;

		// 기본 버튼은 SizeBox_Tab_n로 감싸여 있다. 그 자리(탭 줄 슬롯 여백)를 그대로 이어받는다.
		UWidget* Old = Tree.FindWidget(FName(*TabWrapperName(TabIndex)));
		if (!Old)
		{
			Old = Tree.FindWidget(FName(*TabButtonName(TabIndex)));
		}
		UPanelWidget* Outer = Old ? Old->GetParent() : nullptr;
		if (!Outer) continue;

		UNF_BuildShopTabWidget* Tab = ConstructNamed<UNF_BuildShopTabWidget>(Tree, OutNewWidgets, TabWidgetName(TabIndex), TabClass);
		if (!Tab) continue;
		Tab->SetLabel(CategoryTabs[TabIndex].Label);
		if (NF_BuildWidgetUtils::ReplaceChild(Outer, Old, Tab))
		{
			bReplaced = true;
		}
	}
	return bReplaced;
}

// @Owner: 황준현 | 2026-11-19. 화면 전체 프레임 안에
//   [제목]
//   [무기][장비][스킬]          | 현재 장착  선택 중 / 최대 코스트
//   [선택한 탭의 카테고리 열들]  | 장착 칸(격자) / 검증 문구 / 적용·닫기
// 으로 위젯 트리를 다시 짠다. BP가 엔트리를 채우는 ScrollBox와 MVVM 바인딩은 그대로 두고 위치만 옮긴다.
// WBP에 탭 배치(WidgetSwitcher_Categories)가 없을 때 런타임에서 쓴다.
bool UNF_BuildShopScreenWidget::BuildTabbedLayoutInTree(UWidgetTree& Tree, TArray<UWidget*>& OutNewWidgets) const
{
	UCanvasPanel* Canvas = Cast<UCanvasPanel>(Tree.RootWidget);
	UPanelWidget* Categories = Cast<UPanelWidget>(Tree.FindWidget(CatalogWidgetName));
	if (!Canvas || !Categories || CategoryTabs.IsEmpty() || Tree.FindWidget(CategorySwitcherName))
	{
		return false;
	}
	const TArray<UWidget*> OriginalCanvasChildren = Canvas->GetAllChildren();

	// 1. 화면 전체 프레임. 배경은 기존 배경 Border의 브러시와 색을 그대로 쓴다.
	UBorder* Frame = ConstructNamed<UBorder>(Tree, OutNewWidgets, TEXT("Border_ShopFrame"));
	if (const UBorder* OldBackground = Cast<UBorder>(Tree.FindWidget(BackgroundWidgetName)))
	{
		Frame->SetBrush(OldBackground->Background);
		Frame->SetBrushColor(OldBackground->GetBrushColor());
	}
	else
	{
		Frame->SetBrushColor(FallbackFrameColor);
	}
	Frame->SetPadding(ShopFramePadding);
	Frame->SetHorizontalAlignment(HAlign_Fill);
	Frame->SetVerticalAlignment(VAlign_Fill);
	if (UCanvasPanelSlot* FrameSlot = Canvas->AddChildToCanvas(Frame))
	{
		FrameSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		FrameSlot->SetOffsets(ShopFrameMargin);
		FrameSlot->SetAlignment(FVector2D::ZeroVector);
	}

	UVerticalBox* FrameRoot = ConstructNamed<UVerticalBox>(Tree, OutNewWidgets, TEXT("VerticalBox_Frame"));
	Frame->SetContent(FrameRoot);

	// 2. 맨 윗줄: 제목. 원래 코스트 위젯은 MVVM 바인딩이 걸려 있어 지우지 않고, 장착 현황에 코스트를 띄우면 숨긴다.
	UHorizontalBox* HeaderRow = ConstructNamed<UHorizontalBox>(Tree, OutNewWidgets, TEXT("HorizontalBox_Header"));
	FrameRoot->AddChildToVerticalBox(HeaderRow);
	FSlateFontInfo TabFont;
	if (UWidget* Title = DetachFromTree(Tree, TitleWidgetName))
	{
		if (const UTextBlock* TitleText = Cast<UTextBlock>(Title))
		{
			TabFont = TitleText->GetFont();
		}
		HeaderRow->AddChildToHorizontalBox(Title)->SetVerticalAlignment(VAlign_Center);
	}
	USpacer* HeaderSpacer = ConstructNamed<USpacer>(Tree, OutNewWidgets, TEXT("Spacer_Header"));
	HeaderRow->AddChildToHorizontalBox(HeaderSpacer)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	if (UWidget* Cost = DetachFromTree(Tree, CostWidgetName))
	{
		HeaderRow->AddChildToHorizontalBox(Cost)->SetVerticalAlignment(VAlign_Center);
		if (bShowCostInLoadout)
		{
			Cost->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	TabFont.Size = TabLabelSize;

	// 3. 본문: 왼쪽(탭 + 카테고리) | 오른쪽(장착 현황 + 버튼).
	UHorizontalBox* Body = ConstructNamed<UHorizontalBox>(Tree, OutNewWidgets, TEXT("HorizontalBox_Body"));
	if (UVerticalBoxSlot* BodySlot = FrameRoot->AddChildToVerticalBox(Body))
	{
		BodySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		BodySlot->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
	}
	const float RightRatio = FMath::Clamp(LoadoutWidthRatio, 0.15f, 0.6f);

	UVerticalBox* Left = ConstructNamed<UVerticalBox>(Tree, OutNewWidgets, TEXT("VerticalBox_Left"));
	if (UHorizontalBoxSlot* LeftSlot = Body->AddChildToHorizontalBox(Left))
	{
		LeftSlot->SetSize(MakeFillSize(1.f - RightRatio));
		LeftSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// 3-1. 탭 버튼 줄. 클릭 연결은 런타임에 FinishTabbedLayout이 이름(BTN_Tab_n)으로 찾아 한다.
	UHorizontalBox* TabBar = ConstructNamed<UHorizontalBox>(Tree, OutNewWidgets, TEXT("HorizontalBox_Tabs"));
	Left->AddChildToVerticalBox(TabBar);
	for (int32 TabIndex = 0; TabIndex < CategoryTabs.Num(); ++TabIndex)
	{
		UNF_BuildShopTabButtonWidget* Button = ConstructNamed<UNF_BuildShopTabButtonWidget>(Tree, OutNewWidgets, TabButtonName(TabIndex));
		if (bOverrideTabButtonStyle)
		{
			Button->SetStyle(TabButtonStyle);
		}
		Button->SetBackgroundColor(TabIndex == 0 ? TabSelectedColor : TabIdleColor);

		UTextBlock* Label = ConstructNamed<UTextBlock>(Tree, OutNewWidgets, TabLabelName(TabIndex));
		Label->SetText(CategoryTabs[TabIndex].Label);
		Label->SetFont(TabFont);
		Label->SetJustification(ETextJustify::Center);
		Label->SetColorAndOpacity(FSlateColor(TabIndex == 0 ? TabLabelSelectedColor : TabLabelIdleColor));
		Button->SetContent(Label);
		if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(Label->Slot))
		{
			LabelSlot->SetPadding(FMargin(16.f, 6.f));
		}

		USizeBox* ButtonSize = ConstructNamed<USizeBox>(Tree, OutNewWidgets, FString::Printf(TEXT("SizeBox_Tab_%d"), TabIndex));
		ButtonSize->SetMinDesiredWidth(TabMinWidth);
		ButtonSize->SetContent(Button);
		if (UHorizontalBoxSlot* TabSlot = TabBar->AddChildToHorizontalBox(ButtonSize))
		{
			TabSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		}
	}

	// 3-2. 카테고리 열들을 탭별 화면으로 나눈다. 카탈로그 루트(CatalogWidgetName)는 그대로 두고
	// 그 안을 탭 전환기 하나로 바꿔서, 높이·툴팁·묶음 처리가 지금처럼 카탈로그 루트 아래를 찾게 한다.
	const TArray<UWidget*> Columns = Categories->GetAllChildren();
	// 떼어낸 위젯은 트리에서 찾을 수 없으므로, 목록 → 열 대응을 먼저 구해 둔다.
	TMap<FName, UWidget*> ColumnByList;
	for (const FNF_BuildShopCategoryTab& Tab : CategoryTabs)
	{
		for (const FName& ListName : Tab.ListNames)
		{
			UWidget* Column = Tree.FindWidget(ListName);
			while (Column && Column->GetParent() && Column->GetParent() != Categories)
			{
				Column = Column->GetParent();
			}
			if (Column && Column->GetParent() == Categories)
			{
				ColumnByList.Add(ListName, Column);
			}
		}
	}
	Categories->ClearChildren();
	Categories->RemoveFromParent();
	if (UVerticalBoxSlot* CatalogSlot = Left->AddChildToVerticalBox(Categories))
	{
		CatalogSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CatalogSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	}

	UWidgetSwitcher* Switcher = ConstructNamed<UWidgetSwitcher>(Tree, OutNewWidgets, CategorySwitcherName.ToString());
	UPanelSlot* SwitcherSlot = Categories->AddChild(Switcher);
	if (UHorizontalBoxSlot* HSlot = Cast<UHorizontalBoxSlot>(SwitcherSlot))
	{
		HSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		HSlot->SetVerticalAlignment(VAlign_Fill);
	}
	else if (UVerticalBoxSlot* VSlot = Cast<UVerticalBoxSlot>(SwitcherSlot))
	{
		VSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	TSet<UWidget*> PlacedColumns;
	TArray<UHorizontalBox*> Pages;
	for (int32 TabIndex = 0; TabIndex < CategoryTabs.Num(); ++TabIndex)
	{
		const FNF_BuildShopCategoryTab& Tab = CategoryTabs[TabIndex];
		UHorizontalBox* Page = ConstructNamed<UHorizontalBox>(Tree, OutNewWidgets, FString::Printf(TEXT("HorizontalBox_Page_%d"), TabIndex));
		if (UWidgetSwitcherSlot* PageSlot = Cast<UWidgetSwitcherSlot>(Switcher->AddChild(Page)))
		{
			PageSlot->SetHorizontalAlignment(HAlign_Fill);
			PageSlot->SetVerticalAlignment(VAlign_Fill);
		}
		Pages.Add(Page);

		for (const FName& ListName : Tab.ListNames)
		{
			UWidget* Column = ColumnByList.FindRef(ListName);
			if (!Column || PlacedColumns.Contains(Column))
			{
				UE_LOG(LogTemp, Warning, TEXT("BuildShop: 탭 '%s'의 목록 '%s'를 카탈로그 열에서 찾지 못했습니다."),
					*Tab.Label.ToString(), *ListName.ToString());
				continue;
			}
			PlacedColumns.Add(Column);
			if (UHorizontalBoxSlot* ColumnSlot = Page->AddChildToHorizontalBox(Column))
			{
				ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				ColumnSlot->SetVerticalAlignment(VAlign_Fill);
				ColumnSlot->SetPadding(FMargin(4.f, 0.f));
			}
		}
	}
	// 어느 탭에도 지정되지 않은 열은 사라지지 않도록 마지막 탭에 붙인다.
	for (UWidget* Column : Columns)
	{
		if (PlacedColumns.Contains(Column) || Pages.IsEmpty()) continue;
		UE_LOG(LogTemp, Warning, TEXT("BuildShop: 탭에 지정되지 않은 카탈로그 열 '%s'를 마지막 탭에 넣었습니다."), *Column->GetName());
		if (UHorizontalBoxSlot* ColumnSlot = Pages.Last()->AddChildToHorizontalBox(Column))
		{
			ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			ColumnSlot->SetVerticalAlignment(VAlign_Fill);
			ColumnSlot->SetPadding(FMargin(4.f, 0.f));
		}
	}

	// 4. 오른쪽: 장착 현황 + 검증 문구 + 버튼.
	UVerticalBox* Right = ConstructNamed<UVerticalBox>(Tree, OutNewWidgets, TEXT("VerticalBox_Right"));
	if (UHorizontalBoxSlot* RightSlot = Body->AddChildToHorizontalBox(Right))
	{
		RightSlot->SetSize(MakeFillSize(RightRatio));
		RightSlot->SetVerticalAlignment(VAlign_Fill);
		RightSlot->SetPadding(FMargin(20.f, 0.f, 0.f, 0.f));
	}

	UWidget* Panel = DetachFromTree(Tree, LoadoutPanelWidgetName);
	if (!Panel && LoadoutPanelClass)
	{
		Panel = ConstructNamed<UUserWidget>(Tree, OutNewWidgets, LoadoutPanelWidgetName.ToString(), LoadoutPanelClass);
	}
	if (Panel)
	{
		if (UVerticalBoxSlot* PanelSlot = Right->AddChildToVerticalBox(Panel))
		{
			PanelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			PanelSlot->SetHorizontalAlignment(HAlign_Fill);
			PanelSlot->SetVerticalAlignment(VAlign_Fill);
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("BuildShop: LoadoutPanelClass가 비어 있어 장착 현황 패널을 만들지 않았습니다."));
	}

	if (UWidget* Validation = DetachFromTree(Tree, ValidationWidgetName))
	{
		if (UVerticalBoxSlot* ValidationSlot = Right->AddChildToVerticalBox(Validation))
		{
			ValidationSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
		}
	}
	UHorizontalBox* ButtonRow = ConstructNamed<UHorizontalBox>(Tree, OutNewWidgets, TEXT("HorizontalBox_Footer"));
	if (UVerticalBoxSlot* ButtonRowSlot = Right->AddChildToVerticalBox(ButtonRow))
	{
		ButtonRowSlot->SetHorizontalAlignment(HAlign_Right);
		ButtonRowSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	}
	for (const FName& ButtonName : FooterButtonNames)
	{
		if (UWidget* Button = DetachFromTree(Tree, ButtonName))
		{
			ButtonRow->AddChildToHorizontalBox(Button)->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
		}
	}

	// 5. 필요한 위젯을 모두 옮겼으니, Canvas에 남은 예전 배치(배경 Border 등)는 숨긴다(지우지는 않는다).
	for (UWidget* Child : OriginalCanvasChildren)
	{
		if (Child && Child->GetParent() == Canvas && !Child->IsA<UNF_BuildCostWarningPopupWidget>())
		{
			Child->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	ReplaceTabButtonsInTree(Tree, TabWidgetClass, OutNewWidgets);
	return true;
}

bool UNF_BuildShopScreenWidget::BuildTabbedLayout()
{
	TArray<UWidget*> NewWidgets;
	if (!WidgetTree || !BuildTabbedLayoutInTree(*WidgetTree, NewWidgets))
	{
		UE_LOG(LogTemp, Warning, TEXT("BuildShop %s: 루트 CanvasPanel 또는 '%s'가 없어 탭 배치 대신 기존 배치를 씁니다."),
			*GetName(), *CatalogWidgetName.ToString());
		return false;
	}
	if (!IsValid(LoadoutPanel))
	{
		LoadoutPanel = Cast<UNF_BuildLoadoutPanelWidget>(WidgetTree->FindWidget(LoadoutPanelWidgetName));
	}
	FinishTabbedLayout(Cast<UWidgetSwitcher>(WidgetTree->FindWidget(CategorySwitcherName)));
	return true;
}

// 탭 배치가 트리에 있을 때(런타임에 만들었든 WBP에 구워 뒀든) 클릭 연결과 장착 현황 마무리를 한다.
void UNF_BuildShopScreenWidget::FinishTabbedLayout(UWidgetSwitcher* Switcher)
{
	CategorySwitcher = Switcher;
	TabButtons.Reset();
	TabLabels.Reset();
	TabWidgets.Reset();
	for (int32 TabIndex = 0; TabIndex < CategoryTabs.Num(); ++TabIndex)
	{
		// 탭 WBP(Tab_n)가 있으면 그걸 쓰고, 없으면 기본 버튼(BTN_Tab_n)을 쓴다.
		UNF_BuildShopTabWidget* TabWidget = Cast<UNF_BuildShopTabWidget>(GetWidgetFromName(FName(*TabWidgetName(TabIndex))));
		if (TabWidget)
		{
			TabWidget->Setup(TabIndex, UNF_BuildShopTabWidget::FOnTabSelected::CreateUObject(this, &ThisClass::SelectCategoryTab));
		}
		TabWidgets.Add(TabWidget);

		UNF_BuildShopTabButtonWidget* Button = Cast<UNF_BuildShopTabButtonWidget>(GetWidgetFromName(FName(*TabButtonName(TabIndex))));
		if (Button)
		{
			Button->Setup(TabIndex, UNF_BuildShopTabButtonWidget::FOnTabSelected::CreateUObject(this, &ThisClass::SelectCategoryTab));
		}
		TabButtons.Add(Button);
		TabLabels.Add(Cast<UTextBlock>(GetWidgetFromName(FName(*TabLabelName(TabIndex)))));
	}

	if (IsValid(LoadoutPanel))
	{
		if (bShowCostInLoadout)
		{
			LoadoutPanel->ShowCostNextToTitle();
		}
		LoadoutPanel->ArrangeSlotsInGrid(LoadoutGridColumns, LoadoutGridPadding);
		LoadoutPanel->SetCatalogIcons(CatalogGroupLayouts);
	}
	MakeCatalogScrollable(GetWidgetFromName(CatalogWidgetName));
	SelectCategoryTab(0);
}

void UNF_BuildShopScreenWidget::SelectCategoryTab(int32 TabIndex)
{
	UWidgetSwitcher* Switcher = CategorySwitcher.Get();
	if (!Switcher || !CategoryTabs.IsValidIndex(TabIndex)) return;

	ActiveTabIndex = TabIndex;
	Switcher->SetActiveWidgetIndex(TabIndex);
	for (int32 Index = 0; Index < TabWidgets.Num(); ++Index)
	{
		if (UNF_BuildShopTabWidget* TabWidget = TabWidgets[Index].Get())
		{
			TabWidget->SetSelected(Index == TabIndex);
		}
	}
	for (int32 Index = 0; Index < TabButtons.Num(); ++Index)
	{
		const bool bSelected = Index == TabIndex;
		if (UNF_BuildShopTabButtonWidget* Button = TabButtons[Index].Get())
		{
			Button->SetBackgroundColor(bSelected ? TabSelectedColor : TabIdleColor);
		}
		if (TabLabels.IsValidIndex(Index))
		{
			if (UTextBlock* Label = TabLabels[Index].Get())
			{
				Label->SetColorAndOpacity(FSlateColor(bSelected ? TabLabelSelectedColor : TabLabelIdleColor));
			}
		}
	}
}

FReply UNF_BuildShopScreenWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Three && IsValid(ShopViewModel.Get()))
	{
		const bool bCanChooseC = ShopViewModel->GetLoadoutSlots().ContainsByPredicate([](const FNF_BuildShopSlotViewData& SlotData)
		{
			return SlotData.ItemType == ENF_ItemType::ActiveSkill && SlotData.SlotIndex == 2 && SlotData.bCanChooseSlot;
		});
		if (bCanChooseC)
		{
			ShopViewModel->AssignSelectedActiveSkill(2);
			return FReply::Handled();
		}
	}
	if (Event.GetKey() == EKeys::Escape && IsValid(ShopViewModel.Get()))
	{
		// @Owner: 황준현 | 2026-11-30. 칸 선택 팝업이 떠 있으면 팝업만 닫고 상점 화면으로 돌아간다.
		// 대기 중인 스킬이 없을 때만 상점을 닫는다.
		if (!ShopViewModel->CancelPendingSkillSlot())
		{
			ShopViewModel->RequestClose();
		}
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
