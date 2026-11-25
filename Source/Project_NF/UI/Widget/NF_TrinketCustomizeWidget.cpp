#include "UI/Widget/NF_TrinketCustomizeWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/Lobby/NF_LobbyCameraDirector.h"
#include "Core/Lobby/NF_TrinketPreviewStage.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketConfigDataAsset.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketDataAsset.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketLoadoutSubsystem.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketSettings.h"
#include "TimerManager.h"
#include "UI/SubSystem/NF_UIManagerSubsystem.h"

namespace
{
	const FLinearColor NormalButtonColor(0.08f, 0.12f, 0.2f, 0.85f);
	const FLinearColor SelectedButtonColor(0.08f, 0.38f, 0.75f, 1.0f);
	const FLinearColor ExitButtonColor(0.25f, 0.25f, 0.25f, 0.9f);

	ENF_WeaponType GetPreviewWeaponType(const FNF_TrinketPreviewWeapon& PreviewWeapon)
	{
		return IsValid(PreviewWeapon.WeaponData) ? PreviewWeapon.WeaponData->WeaponType : ENF_WeaponType::None;
	}
}

void UNF_TrinketCustomizeButtonProxy::HandleClicked()
{
	if (UNF_TrinketCustomizeWidget* Widget = Owner.Get())
	{
		if (bWeapon)
		{
			Widget->HandleWeaponClicked(Index);
		}
		else
		{
			Widget->HandleTrinketClicked(Index);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Lifecycle

void UNF_TrinketCustomizeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildWidgetTree();
	if (ExitButton)
	{
		ExitButton->OnClicked.AddDynamic(this, &ThisClass::HandleExitClicked);
	}
	if (ApplyAllButton)
	{
		ApplyAllButton->OnClicked.AddDynamic(this, &ThisClass::HandleApplyAllClicked);
	}
}

void UNF_TrinketCustomizeWidget::NativeConstruct()
{
	Super::NativeConstruct();

	Config = UNF_TrinketSettings::LoadTrinketConfig();
	const UGameInstance* GameInstance = GetGameInstance();
	Loadout = GameInstance ? GameInstance->GetSubsystem<UNF_TrinketLoadoutSubsystem>() : nullptr;

	SelectedWeaponIndex = INDEX_NONE;
	bTransitioning = false;
	bClosing = false;
	ApplyAllButton->SetIsEnabled(false);
	ClearStatus();

	WeaponList->ClearChildren();
	WeaponButtons.Reset();
	Proxies.Reset();
	TrinketPanel->SetVisibility(ESlateVisibility::Collapsed);

	if (IsValid(Config) == false)
	{
		AddLabel(WeaponList, NSLOCTEXT("NFTrinket", "NoConfig", "악세사리 Config가 지정되지 않았습니다."), 18, FMargin(0.0f, 8.0f));
		return;
	}

	for (int32 Index = 0; Index < Config->PreviewWeapons.Num(); ++Index)
	{
		const FNF_TrinketPreviewWeapon& PreviewWeapon = Config->PreviewWeapons[Index];
		if (GetPreviewWeaponType(PreviewWeapon) == ENF_WeaponType::None)
			continue;

		UButton* Button = AddTextButton(WeaponList, PreviewWeapon.DisplayName, NAME_None, 280.0f, 64.0f, FMargin(0.0f, 6.0f));
		UNF_TrinketCustomizeButtonProxy* Proxy = NewObject<UNF_TrinketCustomizeButtonProxy>(this);
		Proxy->Owner = this;
		Proxy->bWeapon = true;
		Proxy->Index = Index;
		Button->OnClicked.AddDynamic(Proxy, &UNF_TrinketCustomizeButtonProxy::HandleClicked);
		Proxies.Add(Proxy);
		WeaponButtons.SetNum(FMath::Max(WeaponButtons.Num(), Index + 1));
		WeaponButtons[Index] = Button;
	}
	RefreshHighlights();
}

void UNF_TrinketCustomizeWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FadeTimer);
		World->GetTimerManager().ClearTimer(StatusTimer);
	}

	// 나가기 버튼이 아닌 이유로(페이드 도중 포함) 닫혀도 로비 카메라·화면 밝기·시작 화면은 되돌린다.
	if (Stage.IsValid() || bTransitioning)
	{
		ReturnToLobbyCamera();
		if (APlayerController* Controller = GetController(); Controller && Controller->PlayerCameraManager)
		{
			Controller->PlayerCameraManager->StopCameraFade();
		}
	}
	bTransitioning = false;
	if (UUserWidget* Widget = ReturnWidget.Get())
	{
		Widget->SetVisibility(ReturnWidgetVisibility);
	}
	ReturnWidget.Reset();

	Super::NativeDestruct();
}

void UNF_TrinketCustomizeWidget::SetReturnWidget(UUserWidget* Widget)
{
	ReturnWidget = Widget;
	if (IsValid(Widget))
	{
		ReturnWidgetVisibility = Widget->GetVisibility();
		Widget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Input

void UNF_TrinketCustomizeWidget::HandleWeaponClicked(const int32 WeaponIndex)
{
	if (bTransitioning || bClosing || IsValid(Config) == false || Config->PreviewWeapons.IsValidIndex(WeaponIndex) == false)
		return;
	if (WeaponIndex == SelectedWeaponIndex)
		return;

	FadeThrough([this, WeaponIndex]()
	{
		ShowWeaponOnStage(WeaponIndex);
	});
}

void UNF_TrinketCustomizeWidget::HandleTrinketClicked(const int32 TrinketIndex)
{
	if (bTransitioning || bClosing || IsValid(Config) == false || TrinketOptions.IsValidIndex(TrinketIndex) == false ||
		Config->PreviewWeapons.IsValidIndex(SelectedWeaponIndex) == false)
		return;

	const FNF_TrinketPreviewWeapon& PreviewWeapon = Config->PreviewWeapons[SelectedWeaponIndex];
	UNF_TrinketDataAsset* Trinket = TrinketOptions[TrinketIndex];
	if (Loadout)
	{
		Loadout->SetTrinket(GetPreviewWeaponType(PreviewWeapon), Trinket);
	}
	if (ANF_TrinketPreviewStage* PreviewStage = Stage.Get())
	{
		PreviewStage->ShowTrinket(Trinket, Config->FindMount(PreviewWeapon.WeaponData));
	}
	RefreshHighlights();
}

void UNF_TrinketCustomizeWidget::HandleExitClicked()
{
	if (bTransitioning || bClosing)
		return;

	// 총을 보고 있지 않으면 카메라가 그대로이므로 바로 닫는다.
	if (Stage.IsValid() == false)
	{
		CloseScreen();
		return;
	}

	bClosing = true;
	FadeThrough([this]()
	{
		ReturnToLobbyCamera();
	});
}

void UNF_TrinketCustomizeWidget::HandleApplyAllClicked()
{
	if (bTransitioning || bClosing || IsValid(Config) == false || Loadout == nullptr ||
		Config->PreviewWeapons.IsValidIndex(SelectedWeaponIndex) == false)
		return;

	// 지금 보고 있는 총에 보이는 악세사리(없음 포함)를 그대로 모든 총에 저장한다.
	UNF_TrinketDataAsset* Trinket = const_cast<UNF_TrinketDataAsset*>(GetSelectedTrinket());
	for (const FNF_TrinketPreviewWeapon& PreviewWeapon : Config->PreviewWeapons)
	{
		const ENF_WeaponType WeaponType = GetPreviewWeaponType(PreviewWeapon);
		if (WeaponType != ENF_WeaponType::None)
		{
			Loadout->SetTrinket(WeaponType, Trinket);
		}
	}
	RefreshHighlights();

	FText TrinketName = NoTrinketText;
	if (Trinket)
	{
		TrinketName = Trinket->DisplayName.IsEmpty() ? FText::FromString(Trinket->GetName()) : Trinket->DisplayName;
	}
	ShowStatus(FText::Format(NSLOCTEXT("NFTrinket", "ApplyAllDone", "모든 총에 '{0}'을(를) 적용했습니다."), TrinketName));
}

void UNF_TrinketCustomizeWidget::ShowStatus(const FText& Message)
{
	if (StatusLabel == nullptr)
		return;

	StatusLabel->SetText(Message);
	StatusLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UWorld* World = GetWorld(); World && StatusDuration > 0.0f)
	{
		World->GetTimerManager().SetTimer(StatusTimer, FTimerDelegate::CreateUObject(this, &ThisClass::ClearStatus), StatusDuration, false);
	}
}

void UNF_TrinketCustomizeWidget::ClearStatus()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StatusTimer);
	}
	if (StatusLabel)
	{
		StatusLabel->SetVisibility(ESlateVisibility::Collapsed);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Stage / camera

void UNF_TrinketCustomizeWidget::FadeThrough(TFunction<void()> OnDark)
{
	APlayerController* Controller = GetController();
	APlayerCameraManager* CameraManager = Controller ? Controller->PlayerCameraManager : nullptr;
	UWorld* World = GetWorld();
	if (CameraManager == nullptr || World == nullptr || FadeDuration <= KINDA_SMALL_NUMBER)
	{
		OnDark();
		if (bClosing)
		{
			CloseScreen();
		}
		return;
	}

	bTransitioning = true;
	CameraManager->StartCameraFade(0.0f, 1.0f, FadeDuration, FLinearColor::Black, false, true);

	TWeakObjectPtr<APlayerCameraManager> WeakCameraManager = CameraManager;
	World->GetTimerManager().SetTimer(FadeTimer, FTimerDelegate::CreateWeakLambda(this,
		[this, WeakCameraManager, OnDark = MoveTemp(OnDark)]()
		{
			OnDark();
			if (APlayerCameraManager* Manager = WeakCameraManager.Get())
			{
				Manager->StartCameraFade(1.0f, 0.0f, FadeDuration, FLinearColor::Black, false, false);
			}
			bTransitioning = false;
			if (bClosing)
			{
				CloseScreen();
			}
		}), FadeDuration, false);
}

void UNF_TrinketCustomizeWidget::ShowWeaponOnStage(const int32 WeaponIndex)
{
	if (IsValid(Config) == false || Config->PreviewWeapons.IsValidIndex(WeaponIndex) == false)
		return;

	UWorld* World = GetWorld();
	if (Stage.IsValid() == false && World)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Stage = World->SpawnActor<ANF_TrinketPreviewStage>(ANF_TrinketPreviewStage::StaticClass(),
			ANF_TrinketPreviewStage::GetDefaultSpawnOffset(), FRotator::ZeroRotator, Params);
	}
	ANF_TrinketPreviewStage* PreviewStage = Stage.Get();
	if (PreviewStage == nullptr)
		return;

	SelectedWeaponIndex = WeaponIndex;
	const FNF_TrinketPreviewWeapon& PreviewWeapon = Config->PreviewWeapons[WeaponIndex];
	PreviewStage->ShowWeapon(PreviewWeapon.WeaponData);
	PreviewStage->ShowTrinket(GetSelectedTrinket(), Config->FindMount(PreviewWeapon.WeaponData));

	// 로비 연출 카메라가 매 프레임 뷰를 되찾지 않도록 멈추고 무대 카메라로 바꾼다.
	if (ANF_LobbyCameraDirector* Director = FindDirector())
	{
		Director->SetCameraSuspended(true);
	}
	if (APlayerController* Controller = GetController())
	{
		Controller->SetViewTarget(PreviewStage);
	}

	RebuildTrinketList();
	TrinketPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	ApplyAllButton->SetIsEnabled(true);
	ClearStatus();
	RefreshHighlights();
}

void UNF_TrinketCustomizeWidget::ReturnToLobbyCamera()
{
	if (ANF_LobbyCameraDirector* Director = FindDirector())
	{
		Director->SetCameraSuspended(false);
	}
	if (ANF_TrinketPreviewStage* PreviewStage = Stage.Get())
	{
		PreviewStage->Destroy();
	}
	Stage.Reset();
	SelectedWeaponIndex = INDEX_NONE;
	if (ApplyAllButton)
	{
		ApplyAllButton->SetIsEnabled(false);
	}
	ClearStatus();
	if (TrinketPanel)
	{
		TrinketPanel->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UNF_TrinketCustomizeWidget::CloseScreen()
{
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	UNF_UIManagerSubsystem* UIManager = LocalPlayer ? LocalPlayer->GetSubsystem<UNF_UIManagerSubsystem>() : nullptr;
	if (IsValid(UIManager) == false || UIManager->RemoveWidget(this) == false)
	{
		RemoveFromParent();
	}
}

APlayerController* UNF_TrinketCustomizeWidget::GetController() const
{
	return GetOwningPlayer();
}

ANF_LobbyCameraDirector* UNF_TrinketCustomizeWidget::FindDirector() const
{
	UWorld* World = GetWorld();
	if (World == nullptr)
		return nullptr;

	for (TActorIterator<ANF_LobbyCameraDirector> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

const UNF_TrinketDataAsset* UNF_TrinketCustomizeWidget::GetSelectedTrinket() const
{
	if (IsValid(Config) == false || Config->PreviewWeapons.IsValidIndex(SelectedWeaponIndex) == false)
		return nullptr;

	const ENF_WeaponType WeaponType = GetPreviewWeaponType(Config->PreviewWeapons[SelectedWeaponIndex]);

	// 게임에서 서버로 보내는 값과 같게 맞춘다. 저장값이 있으면 저장값, 없으면 Config 기본값.
	if (Loadout && Loadout->HasSavedLoadout())
	{
		return Loadout->GetTrinket(WeaponType);
	}
	const FNF_TrinketSelection* Default = Config->DefaultSelections.FindByPredicate([WeaponType](const FNF_TrinketSelection& Selection)
	{
		return Selection.WeaponType == WeaponType;
	});
	return Default ? Default->Trinket.Get() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// Widgets

void UNF_TrinketCustomizeWidget::RebuildTrinketList()
{
	TrinketList->ClearChildren();
	TrinketButtons.Reset();
	TrinketOptions.Reset();
	Proxies.RemoveAll([](const TObjectPtr<UNF_TrinketCustomizeButtonProxy>& Proxy)
	{
		return Proxy == nullptr || Proxy->bWeapon == false;
	});

	// 0번은 장착 해제.
	TrinketOptions.Add(nullptr);
	if (IsValid(Config))
	{
		for (UNF_TrinketDataAsset* Trinket : Config->Trinkets)
		{
			if (IsValid(Trinket) && (Loadout == nullptr || Loadout->IsUnlocked(Trinket)))
			{
				TrinketOptions.Add(Trinket);
			}
		}
	}

	for (int32 Index = 0; Index < TrinketOptions.Num(); ++Index)
	{
		const UNF_TrinketDataAsset* Trinket = TrinketOptions[Index];
		FText Label = NoTrinketText;
		if (Trinket)
		{
			Label = Trinket->DisplayName.IsEmpty() ? FText::FromString(Trinket->GetName()) : Trinket->DisplayName;
		}

		UButton* Button = AddTextButton(TrinketList, Label, NAME_None, 280.0f, 56.0f, FMargin(0.0f, 5.0f));
		UNF_TrinketCustomizeButtonProxy* Proxy = NewObject<UNF_TrinketCustomizeButtonProxy>(this);
		Proxy->Owner = this;
		Proxy->bWeapon = false;
		Proxy->Index = Index;
		Button->OnClicked.AddDynamic(Proxy, &UNF_TrinketCustomizeButtonProxy::HandleClicked);
		Proxies.Add(Proxy);
		TrinketButtons.Add(Button);
	}
}

void UNF_TrinketCustomizeWidget::RefreshHighlights()
{
	for (int32 Index = 0; Index < WeaponButtons.Num(); ++Index)
	{
		if (UButton* Button = WeaponButtons[Index])
		{
			Button->SetBackgroundColor(Index == SelectedWeaponIndex ? SelectedButtonColor : NormalButtonColor);
		}
	}

	const UNF_TrinketDataAsset* Selected = GetSelectedTrinket();
	for (int32 Index = 0; Index < TrinketButtons.Num(); ++Index)
	{
		if (UButton* Button = TrinketButtons[Index])
		{
			const bool bSelected = TrinketOptions.IsValidIndex(Index) && TrinketOptions[Index] == Selected;
			Button->SetBackgroundColor(bSelected ? SelectedButtonColor : NormalButtonColor);
		}
	}
}

void UNF_TrinketCustomizeWidget::BuildWidgetTree()
{
	if (!WidgetTree)
		return;

	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// 왼쪽: 제목 + 무기 버튼
	UVerticalBox* LeftPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LeftPanel"));
	if (UOverlaySlot* LeftSlot = Root->AddChildToOverlay(LeftPanel))
	{
		LeftSlot->SetHorizontalAlignment(HAlign_Left);
		LeftSlot->SetVerticalAlignment(VAlign_Center);
		LeftSlot->SetPadding(FMargin(80.0f, 0.0f, 0.0f, 0.0f));
	}
	AddLabel(LeftPanel, TitleText, 34, FMargin(0.0f, 0.0f, 0.0f, 18.0f));
	WeaponList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("WeaponList"));
	LeftPanel->AddChildToVerticalBox(WeaponList);

	// 오른쪽: 악세사리 버튼(무기를 고르기 전에는 숨김)
	UVerticalBox* RightPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TrinketPanel"));
	if (UOverlaySlot* RightSlot = Root->AddChildToOverlay(RightPanel))
	{
		RightSlot->SetHorizontalAlignment(HAlign_Right);
		RightSlot->SetVerticalAlignment(VAlign_Center);
		RightSlot->SetPadding(FMargin(0.0f, 0.0f, 80.0f, 0.0f));
	}
	AddLabel(RightPanel, TrinketHeaderText, 28, FMargin(0.0f, 0.0f, 0.0f, 14.0f));
	TrinketList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TrinketList"));
	RightPanel->AddChildToVerticalBox(TrinketList);
	TrinketPanel = RightPanel;
	TrinketPanel->SetVisibility(ESlateVisibility::Collapsed);

	// 아래 가운데: 안내 문구 + [모든 총에 적용] [나가기]
	UVerticalBox* BottomPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BottomPanel"));
	if (UOverlaySlot* BottomSlot = Root->AddChildToOverlay(BottomPanel))
	{
		BottomSlot->SetHorizontalAlignment(HAlign_Center);
		BottomSlot->SetVerticalAlignment(VAlign_Bottom);
		BottomSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 110.0f));
	}
	StatusLabel = AddLabel(BottomPanel, FText::GetEmpty(), 20, FMargin(0.0f, 0.0f, 0.0f, 12.0f));
	if (UVerticalBoxSlot* StatusSlot = Cast<UVerticalBoxSlot>(StatusLabel->Slot))
	{
		StatusSlot->SetHorizontalAlignment(HAlign_Center);
	}
	StatusLabel->SetVisibility(ESlateVisibility::Collapsed);

	UHorizontalBox* BottomRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BottomRow"));
	if (UVerticalBoxSlot* RowSlot = BottomPanel->AddChildToVerticalBox(BottomRow))
	{
		RowSlot->SetHorizontalAlignment(HAlign_Center);
	}
	ApplyAllButton = AddTextButton(BottomRow, ApplyAllText, TEXT("ApplyAllButton"), 360.0f, 72.0f, FMargin());
	ApplyAllButton->SetBackgroundColor(SelectedButtonColor);
	ApplyAllButton->SetIsEnabled(false);
	ExitButton = AddTextButton(BottomRow, ExitText, TEXT("ExitButton"), 360.0f, 72.0f, FMargin(24.0f, 0.0f, 0.0f, 0.0f));
	ExitButton->SetBackgroundColor(ExitButtonColor);
}

UButton* UNF_TrinketCustomizeWidget::AddTextButton(UPanelWidget* Parent, const FText& Text, const FName Name,
	const float Width, const float Height, const FMargin SlotPadding)
{
	USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	SizeBox->SetWidthOverride(Width);
	SizeBox->SetHeightOverride(Height);
	UPanelSlot* PanelSlot = Parent->AddChild(SizeBox);
	if (UVerticalBoxSlot* BoxSlot = Cast<UVerticalBoxSlot>(PanelSlot))
	{
		BoxSlot->SetPadding(SlotPadding);
		BoxSlot->SetHorizontalAlignment(HAlign_Left);
	}
	else if (UHorizontalBoxSlot* RowSlot = Cast<UHorizontalBoxSlot>(PanelSlot))
	{
		RowSlot->SetPadding(SlotPadding);
	}

	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
	Button->SetBackgroundColor(NormalButtonColor);
	SizeBox->SetContent(Button);

	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Label->SetText(Text);
	Label->SetJustification(ETextJustify::Center);
	Label->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	FSlateFontInfo Font = Label->GetFont();
	Font.Size = 22;
	Font.TypefaceFontName = TEXT("Bold");
	Label->SetFont(Font);
	Button->AddChild(Label);
	if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(Label->Slot))
	{
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
	return Button;
}

UTextBlock* UNF_TrinketCustomizeWidget::AddLabel(UPanelWidget* Parent, const FText& Text, const int32 FontSize, const FMargin SlotPadding)
{
	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Label->SetText(Text);
	Label->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	Label->SetShadowOffset(FVector2D(1.0f, 1.0f));
	Label->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f));
	FSlateFontInfo Font = Label->GetFont();
	Font.Size = FontSize;
	Font.TypefaceFontName = TEXT("Bold");
	Label->SetFont(Font);
	if (UVerticalBoxSlot* BoxSlot = Cast<UVerticalBoxSlot>(Parent->AddChild(Label)))
	{
		BoxSlot->SetPadding(SlotPadding);
	}
	return Label;
}
