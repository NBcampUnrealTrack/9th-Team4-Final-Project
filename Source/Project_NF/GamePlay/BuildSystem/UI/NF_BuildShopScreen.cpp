#include "NF_BuildShopScreen.h"
#include "UI/ViewModel/BuildShop/NF_BuildShopViewModel.h"
#include "INotifyFieldValueChanged.h"
#include "InputCoreTypes.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"
#include "Engine/World.h"
#include "GamePlay/BuildSystem/UI/NF_BuildLoadoutPanel.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/ScrollBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBoxSlot.h"
#include "TimerManager.h"

bool UNF_BuildShopScreen::SetShopViewModel(UNF_BuildShopViewModel* InViewModel)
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
	return true;
}

void UNF_BuildShopScreen::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	ApplyLoadoutLayout();
}

void UNF_BuildShopScreen::NativeConstruct()
{
	Super::NativeConstruct();
	RequestApplyEntryHeight();
}

// @Owner: 황준현 | 2026-11-10. 카탈로그를 화면 위 CatalogHeightRatio까지로 줄이고 그 아래에 장착 현황 패널을 둔다.
void UNF_BuildShopScreen::ApplyLoadoutLayout()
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

	LoadoutPanel = WidgetTree->ConstructWidget<UNF_BuildLoadoutPanel>(LoadoutPanelClass, TEXT("LoadoutPanel_Auto"));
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
void UNF_BuildShopScreen::MakeCatalogScrollable(UWidget* CatalogRoot)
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

void UNF_BuildShopScreen::RequestApplyEntryHeight()
{
	if (CatalogEntryHeight <= 0.f) return;
	if (UWorld* World = GetWorld())
	{
		EntryHeightTimer = World->GetTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateUObject(this, &ThisClass::ApplyEntryHeight));
	}
}

void UNF_BuildShopScreen::ApplyEntryHeight()
{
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

FReply UNF_BuildShopScreen::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape && IsValid(ShopViewModel.Get()))
	{
		ShopViewModel->RequestClose();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
