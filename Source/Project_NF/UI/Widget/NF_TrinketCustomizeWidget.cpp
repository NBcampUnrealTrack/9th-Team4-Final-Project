#include "UI/Widget/NF_TrinketCustomizeWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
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
#include "Core/Customization/NF_CharacterPreset.h"
#include "Core/Customization/NF_CharacterPresetSubsystem.h"
#include "Core/Lobby/NF_LobbyCameraDirector.h"
#include "Core/Lobby/NF_LobbyCharacterPreview.h"
#include "Core/Lobby/NF_TrinketPreviewStage.h"
#include "Core/Match/NF_MatchSettings.h"
#include "Core/Match/Lobby/NF_MatchLobbyPlayerController.h"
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
#include "Kismet/GameplayStatics.h"
#include "Project_NF.h"
#include "TimerManager.h"
#include "UI/SubSystem/NF_UIManagerSubsystem.h"

namespace
{
	const FLinearColor ExitButtonColor(0.25f, 0.25f, 0.25f, 0.9f);
	const FName LobbyCharacterTag(TEXT("LobbyCharacter"));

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

void UNF_TrinketCustomizeEntryWidget::SetLabel(const FText& Text)
{
	if (EntryLabel)
	{
		EntryLabel->SetText(Text);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Lifecycle

TSubclassOf<UNF_TrinketCustomizeWidget> UNF_TrinketCustomizeWidget::ResolveWidgetClass()
{
	const UNF_MatchSettings* Settings = GetDefault<UNF_MatchSettings>();
	if (Settings && !Settings->CustomizeWidgetClass.IsNull())
	{
		if (UClass* Loaded = Settings->CustomizeWidgetClass.LoadSynchronous())
		{
			return Loaded;
		}
		UE_LOG(LogProject_NF, Warning, TEXT("[Customize] CustomizeWidgetClass '%s' could not be loaded. Using the native widget."),
			*Settings->CustomizeWidgetClass.ToString());
	}
	return StaticClass();
}

void UNF_TrinketCustomizeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// WBP 자식 클래스는 디자이너 트리가 이미 있다. 순수 C++ 클래스일 때만 코드로 만든다.
	if (!WidgetTree || !WidgetTree->RootWidget)
	{
		BuildWidgetTree();
	}
	CharacterCategoryButton->OnClicked.AddDynamic(this, &ThisClass::HandleCharacterCategoryClicked);
	WeaponCategoryButton->OnClicked.AddDynamic(this, &ThisClass::HandleWeaponCategoryClicked);
	PrevPresetButton->OnClicked.AddDynamic(this, &ThisClass::HandlePrevPresetClicked);
	NextPresetButton->OnClicked.AddDynamic(this, &ThisClass::HandleNextPresetClicked);
	ConfirmPresetButton->OnClicked.AddDynamic(this, &ThisClass::HandleConfirmPresetClicked);
	ApplyAllButton->OnClicked.AddDynamic(this, &ThisClass::HandleApplyAllClicked);
	ExitButton->OnClicked.AddDynamic(this, &ThisClass::HandleExitClicked);
	if (SettingsButton)
	{
		SettingsButton->OnClicked.AddDynamic(this, &ThisClass::HandleSettingsClicked);
		if (!Cast<ANF_MatchLobbyPlayerController>(GetOwningPlayer()))
		{
			SettingsButton->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void UNF_TrinketCustomizeWidget::HandleSettingsClicked()
{
	if (ANF_MatchLobbyPlayerController* LobbyController = Cast<ANF_MatchLobbyPlayerController>(GetOwningPlayer()))
	{
		LobbyController->OpenOptions();
	}
}

void UNF_TrinketCustomizeWidget::NativeConstruct()
{
	Super::NativeConstruct();

	Config = UNF_TrinketSettings::LoadTrinketConfig();
	const UGameInstance* GameInstance = GetGameInstance();
	Loadout = GameInstance ? GameInstance->GetSubsystem<UNF_TrinketLoadoutSubsystem>() : nullptr;
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	Presets = LocalPlayer ? LocalPlayer->GetSubsystem<UNF_CharacterPresetSubsystem>() : nullptr;

	Mode = EMode::Menu;
	SelectedWeaponIndex = INDEX_NONE;
	PreviewPresetIndex = GetBasePresetIndex();
	bTransitioning = false;
	bClosing = false;
	ClearStatus();

	WeaponList->ClearChildren();
	WeaponButtons.Reset();
	Proxies.Reset();

	if (IsValid(Config))
	{
		for (int32 Index = 0; Index < Config->PreviewWeapons.Num(); ++Index)
		{
			const FNF_TrinketPreviewWeapon& PreviewWeapon = Config->PreviewWeapons[Index];
			if (GetPreviewWeaponType(PreviewWeapon) == ENF_WeaponType::None)
				continue;

			UButton* Button = AddListButton(WeaponList, PreviewWeapon.DisplayName, FMargin(24.0f, 5.0f, 0.0f, 5.0f));
			if (Button == nullptr)
				continue;
			UNF_TrinketCustomizeButtonProxy* Proxy = NewObject<UNF_TrinketCustomizeButtonProxy>(this);
			Proxy->Owner = this;
			Proxy->bWeapon = true;
			Proxy->Index = Index;
			Button->OnClicked.AddDynamic(Proxy, &UNF_TrinketCustomizeButtonProxy::HandleClicked);
			Proxies.Add(Proxy);
			WeaponButtons.SetNum(FMath::Max(WeaponButtons.Num(), Index + 1));
			WeaponButtons[Index] = Button;
		}
	}
	if (WeaponButtons.IsEmpty())
	{
		AddLabel(WeaponList, NSLOCTEXT("NFTrinket", "NoConfig", "악세사리 Config가 지정되지 않았습니다."), 18, FMargin(24.0f, 8.0f, 0.0f, 0.0f));
	}

	RefreshModeWidgets();
	RefreshHighlights();
}

void UNF_TrinketCustomizeWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FadeTimer);
		World->GetTimerManager().ClearTimer(StatusTimer);
	}

	// 나가기 버튼이 아닌 이유로(페이드 도중 포함) 닫혀도 로비 카메라·캐릭터 외형·화면 밝기·시작 화면은 되돌린다.
	if (HasCameraOverride() || bTransitioning || Mode == EMode::Character)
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
		// UI 매니저는 새 화면을 올리면서 아래 화면을 이미 Collapsed로 바꿔 둔다. 그 값을 기억했다가 닫을 때 되돌리면
		// (NativeDestruct가 매니저의 RefreshPresentation 뒤에 불리는 경우) 로비 시작 화면이 숨은 채로 남는다.
		const ESlateVisibility Current = Widget->GetVisibility();
		ReturnWidgetVisibility = Current == ESlateVisibility::Collapsed || Current == ESlateVisibility::Hidden
			? ESlateVisibility::SelfHitTestInvisible : Current;
		Widget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Category

void UNF_TrinketCustomizeWidget::HandleCharacterCategoryClicked()
{
	if (bTransitioning || bClosing || Mode == EMode::Character)
		return;

	FadeThrough([this]()
	{
		LeaveWeaponView();
		EnterCharacterView();
	});
}

void UNF_TrinketCustomizeWidget::HandleWeaponCategoryClicked()
{
	if (bTransitioning || bClosing || Mode == EMode::Weapon)
		return;

	if (Mode == EMode::Character)
	{
		// 캐릭터 카메라에서 로비 카메라로 돌아간 뒤 무기 목록을 보여 준다.
		FadeThrough([this]()
		{
			LeaveCharacterView(true);
			SetDirectorSuspended(false);
			Mode = EMode::Weapon;
			RefreshModeWidgets();
			RefreshHighlights();
		});
		return;
	}

	Mode = EMode::Weapon;
	RefreshModeWidgets();
	RefreshHighlights();
}

// ---------------------------------------------------------------------------------------------------------------------
// Character

void UNF_TrinketCustomizeWidget::EnterCharacterView()
{
	Mode = EMode::Character;
	PreviewPresetIndex = GetBasePresetIndex();
	ShowPreviewPreset(PreviewPresetIndex);

	AActor* LobbyCharacter = FindLobbyCharacter();
	UWorld* World = GetWorld();
	if (IsValid(LobbyCharacter) && World && CharacterCamera.IsValid() == false)
	{
		// 캐릭터 경계 상자의 높이가 화면에 다 들어오도록 정면에서 거리를 잡는다.
		const FBox Bounds = LobbyCharacter->GetComponentsBoundingBox(true);
		const FVector Center = Bounds.IsValid ? Bounds.GetCenter() : LobbyCharacter->GetActorLocation() + FVector(0.0f, 0.0f, 90.0f);
		const float HalfHeight = Bounds.IsValid ? FMath::Max(Bounds.GetExtent().Z, 50.0f) : 90.0f;

		ANF_LobbyCameraDirector* Director = FindDirector();
		const FRotator Front = Director ? Director->GetFocusFrontRotation()
			: FRotator(0.0f, LobbyCharacter->GetActorRotation().Yaw + 90.0f, 0.0f);
		const float HalfFovRadians = FMath::DegreesToRadians(CharacterCameraFieldOfView * 0.5f);
		const float Distance = HalfHeight * CharacterFramingMargin / FMath::Tan(HalfFovRadians);
		const FVector CameraLocation = Center + Front.Vector() * Distance;

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACameraActor* Camera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), CameraLocation,
			(Center - CameraLocation).Rotation(), Params);
		if (Camera)
		{
			Camera->GetCameraComponent()->SetFieldOfView(CharacterCameraFieldOfView);
			Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
			CharacterCamera = Camera;
		}
	}

	SetDirectorSuspended(true);
	if (APlayerController* Controller = GetController(); Controller && CharacterCamera.IsValid())
	{
		Controller->SetViewTarget(CharacterCamera.Get());
	}

	ClearStatus();
	RefreshModeWidgets();
	RefreshHighlights();
}

void UNF_TrinketCustomizeWidget::LeaveCharacterView(const bool bRevert)
{
	if (bRevert && PreviewPresetIndex != GetBasePresetIndex())
	{
		// 확정하지 않은 미리보기는 버린다.
		PreviewPresetIndex = GetBasePresetIndex();
		ShowPreviewPreset(PreviewPresetIndex);
	}
	if (ACameraActor* Camera = CharacterCamera.Get())
	{
		Camera->Destroy();
	}
	CharacterCamera.Reset();
	if (Mode == EMode::Character)
	{
		Mode = EMode::Menu;
	}
}

void UNF_TrinketCustomizeWidget::ShowPreviewPreset(const int32 PresetIndex)
{
	FNF_LobbyCharacterPreview::ApplyPreset(FindLobbyCharacter(), PresetIndex);
	RefreshPresetLabel();
}

int32 UNF_TrinketCustomizeWidget::GetBasePresetIndex() const
{
	return Presets && Presets->HasConfirmed() ? Presets->GetConfirmedIndex() : 0;
}

void UNF_TrinketCustomizeWidget::HandlePrevPresetClicked()
{
	if (bTransitioning || bClosing || Mode != EMode::Character)
		return;

	PreviewPresetIndex = NF_CharacterPreset::Wrap(PreviewPresetIndex - 1);
	ShowPreviewPreset(PreviewPresetIndex);
}

void UNF_TrinketCustomizeWidget::HandleNextPresetClicked()
{
	if (bTransitioning || bClosing || Mode != EMode::Character)
		return;

	PreviewPresetIndex = NF_CharacterPreset::Wrap(PreviewPresetIndex + 1);
	ShowPreviewPreset(PreviewPresetIndex);
}

void UNF_TrinketCustomizeWidget::HandleConfirmPresetClicked()
{
	if (bTransitioning || bClosing || Mode != EMode::Character || Presets == nullptr)
		return;

	Presets->ConfirmIndex(PreviewPresetIndex);
	RefreshPresetLabel();
	ShowStatus(FText::Format(NSLOCTEXT("NFTrinket", "PresetConfirmed", "프리셋 {0}을(를) 확정했습니다. 이 모습으로 전투에 나갑니다."),
		FText::AsNumber(PreviewPresetIndex + 1)));
}

void UNF_TrinketCustomizeWidget::RefreshPresetLabel()
{
	if (PresetLabel == nullptr)
		return;

	const bool bConfirmed = Presets && Presets->HasConfirmed() && Presets->GetConfirmedIndex() == PreviewPresetIndex;
	PresetLabel->SetText(FText::Format(
		bConfirmed ? NSLOCTEXT("NFTrinket", "PresetLabelConfirmed", "프리셋 {0} / {1}  (확정됨)")
			: NSLOCTEXT("NFTrinket", "PresetLabel", "프리셋 {0} / {1}"),
		FText::AsNumber(PreviewPresetIndex + 1), FText::AsNumber(NF_CharacterPreset::Count)));
}

// ---------------------------------------------------------------------------------------------------------------------
// Weapon

void UNF_TrinketCustomizeWidget::HandleWeaponClicked(const int32 WeaponIndex)
{
	if (bTransitioning || bClosing || Mode != EMode::Weapon || IsValid(Config) == false ||
		Config->PreviewWeapons.IsValidIndex(WeaponIndex) == false || WeaponIndex == SelectedWeaponIndex)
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

	Mode = EMode::Weapon;
	SelectedWeaponIndex = WeaponIndex;
	const FNF_TrinketPreviewWeapon& PreviewWeapon = Config->PreviewWeapons[WeaponIndex];
	PreviewStage->ShowWeapon(PreviewWeapon.WeaponData);
	PreviewStage->ShowTrinket(GetSelectedTrinket(), Config->FindMount(PreviewWeapon.WeaponData));

	// 로비 연출 카메라가 매 프레임 뷰를 되찾지 않도록 멈추고 무대 카메라로 바꾼다.
	SetDirectorSuspended(true);
	if (APlayerController* Controller = GetController())
	{
		Controller->SetViewTarget(PreviewStage);
	}

	RebuildTrinketList();
	ClearStatus();
	RefreshModeWidgets();
	RefreshHighlights();
}

void UNF_TrinketCustomizeWidget::LeaveWeaponView()
{
	if (ANF_TrinketPreviewStage* PreviewStage = Stage.Get())
	{
		PreviewStage->Destroy();
	}
	Stage.Reset();
	SelectedWeaponIndex = INDEX_NONE;
	if (Mode == EMode::Weapon)
	{
		Mode = EMode::Menu;
	}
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
// Exit / camera

void UNF_TrinketCustomizeWidget::HandleExitClicked()
{
	if (bTransitioning || bClosing)
		return;

	// 로비 카메라 그대로라면(메뉴·무기 목록만 보던 상태) 바로 닫는다.
	if (HasCameraOverride() == false)
	{
		ReturnToLobbyCamera();
		CloseScreen();
		return;
	}

	bClosing = true;
	FadeThrough([this]()
	{
		ReturnToLobbyCamera();
	});
}

void UNF_TrinketCustomizeWidget::ReturnToLobbyCamera()
{
	LeaveCharacterView(true);
	LeaveWeaponView();
	SetDirectorSuspended(false);
	Mode = EMode::Menu;
	ClearStatus();
	RefreshModeWidgets();
	RefreshHighlights();
}

void UNF_TrinketCustomizeWidget::SetDirectorSuspended(const bool bSuspended)
{
	if (ANF_LobbyCameraDirector* Director = FindDirector())
	{
		Director->SetCameraSuspended(bSuspended);
	}
}

bool UNF_TrinketCustomizeWidget::HasCameraOverride() const
{
	return Stage.IsValid() || CharacterCamera.IsValid();
}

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

AActor* UNF_TrinketCustomizeWidget::FindLobbyCharacter() const
{
	if (const ANF_LobbyCameraDirector* Director = FindDirector(); Director && IsValid(Director->GetFocusActor()))
	{
		return Director->GetFocusActor();
	}
	TArray<AActor*> Tagged;
	UGameplayStatics::GetAllActorsWithTag(this, LobbyCharacterTag, Tagged);
	return Tagged.IsEmpty() ? nullptr : Tagged[0];
}

// ---------------------------------------------------------------------------------------------------------------------
// Status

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
// Widgets

void UNF_TrinketCustomizeWidget::RefreshModeWidgets()
{
	const bool bCharacter = Mode == EMode::Character;
	const bool bWeapon = Mode == EMode::Weapon;

	WeaponList->SetVisibility(bWeapon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (WeaponSection)
	{
		WeaponSection->SetVisibility(bWeapon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (PresetSection)
	{
		PresetSection->SetVisibility(bCharacter ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	TrinketPanel->SetVisibility(bWeapon && Stage.IsValid() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	SetButtonShown(PrevPresetButton, bCharacter);
	SetButtonShown(NextPresetButton, bCharacter);
	SetButtonShown(ConfirmPresetButton, bCharacter);
	ConfirmPresetButton->SetIsEnabled(Presets != nullptr);
	PresetLabel->SetVisibility(bCharacter ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	SetButtonShown(ApplyAllButton, bWeapon);
	ApplyAllButton->SetIsEnabled(bWeapon && SelectedWeaponIndex != INDEX_NONE);
}

void UNF_TrinketCustomizeWidget::RefreshHighlights()
{
	CharacterCategoryButton->SetBackgroundColor(Mode == EMode::Character ? SelectedButtonTint : NormalButtonTint);
	WeaponCategoryButton->SetBackgroundColor(Mode == EMode::Weapon ? SelectedButtonTint : NormalButtonTint);

	for (int32 Index = 0; Index < WeaponButtons.Num(); ++Index)
	{
		if (UButton* Button = WeaponButtons[Index])
		{
			Button->SetBackgroundColor(Index == SelectedWeaponIndex ? SelectedButtonTint : NormalButtonTint);
		}
	}

	const UNF_TrinketDataAsset* Selected = GetSelectedTrinket();
	for (int32 Index = 0; Index < TrinketButtons.Num(); ++Index)
	{
		if (UButton* Button = TrinketButtons[Index])
		{
			const bool bSelected = TrinketOptions.IsValidIndex(Index) && TrinketOptions[Index] == Selected;
			Button->SetBackgroundColor(bSelected ? SelectedButtonTint : NormalButtonTint);
		}
	}
}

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

		UButton* Button = AddListButton(TrinketList, Label, FMargin(0.0f, 5.0f));
		if (Button == nullptr)
		{
			TrinketButtons.Add(nullptr);
			continue;
		}
		UNF_TrinketCustomizeButtonProxy* Proxy = NewObject<UNF_TrinketCustomizeButtonProxy>(this);
		Proxy->Owner = this;
		Proxy->bWeapon = false;
		Proxy->Index = Index;
		Button->OnClicked.AddDynamic(Proxy, &UNF_TrinketCustomizeButtonProxy::HandleClicked);
		Proxies.Add(Proxy);
		TrinketButtons.Add(Button);
	}
}

void UNF_TrinketCustomizeWidget::BuildWidgetTree()
{
	if (!WidgetTree)
		return;

	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// 왼쪽: 제목 + [캐릭터] [총기] + (총기 모드) 무기 버튼
	UVerticalBox* LeftPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LeftPanel"));
	if (UOverlaySlot* LeftSlot = Root->AddChildToOverlay(LeftPanel))
	{
		LeftSlot->SetHorizontalAlignment(HAlign_Left);
		LeftSlot->SetVerticalAlignment(VAlign_Center);
		LeftSlot->SetPadding(FMargin(80.0f, 0.0f, 0.0f, 0.0f));
	}
	AddLabel(LeftPanel, TitleText, 34, FMargin(0.0f, 0.0f, 0.0f, 18.0f));
	CharacterCategoryButton = AddTextButton(LeftPanel, CharacterCategoryText, TEXT("CharacterCategoryButton"), 280.0f, 64.0f, FMargin(0.0f, 6.0f));
	WeaponCategoryButton = AddTextButton(LeftPanel, WeaponCategoryText, TEXT("WeaponCategoryButton"), 280.0f, 64.0f, FMargin(0.0f, 6.0f));
	WeaponList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("WeaponList"));
	if (UVerticalBoxSlot* ListSlot = LeftPanel->AddChildToVerticalBox(WeaponList))
	{
		ListSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
	}

	// 오른쪽: 악세사리 버튼(총을 고른 뒤에만 보임)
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

	// 아래 가운데: 프리셋 번호 + 안내 문구 + [이전][다음][확정] / [모든 총에 적용] + [나가기]
	UVerticalBox* BottomPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BottomPanel"));
	if (UOverlaySlot* BottomSlot = Root->AddChildToOverlay(BottomPanel))
	{
		BottomSlot->SetHorizontalAlignment(HAlign_Center);
		BottomSlot->SetVerticalAlignment(VAlign_Bottom);
		BottomSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 110.0f));
	}
	PresetLabel = AddLabel(BottomPanel, FText::GetEmpty(), 26, FMargin(0.0f, 0.0f, 0.0f, 10.0f));
	StatusLabel = AddLabel(BottomPanel, FText::GetEmpty(), 20, FMargin(0.0f, 0.0f, 0.0f, 12.0f));
	for (UTextBlock* Label : {PresetLabel.Get(), StatusLabel.Get()})
	{
		if (UVerticalBoxSlot* LabelSlot = Cast<UVerticalBoxSlot>(Label->Slot))
		{
			LabelSlot->SetHorizontalAlignment(HAlign_Center);
		}
	}
	StatusLabel->SetVisibility(ESlateVisibility::Collapsed);

	UHorizontalBox* BottomRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BottomRow"));
	if (UVerticalBoxSlot* RowSlot = BottomPanel->AddChildToVerticalBox(BottomRow))
	{
		RowSlot->SetHorizontalAlignment(HAlign_Center);
	}
	const FMargin Gap(16.0f, 0.0f, 0.0f, 0.0f);
	PrevPresetButton = AddTextButton(BottomRow, PrevPresetText, TEXT("PrevPresetButton"), 240.0f, 72.0f, FMargin());
	NextPresetButton = AddTextButton(BottomRow, NextPresetText, TEXT("NextPresetButton"), 240.0f, 72.0f, Gap);
	ConfirmPresetButton = AddTextButton(BottomRow, ConfirmPresetText, TEXT("ConfirmPresetButton"), 240.0f, 72.0f, Gap);
	ConfirmPresetButton->SetBackgroundColor(SelectedButtonTint);
	ApplyAllButton = AddTextButton(BottomRow, ApplyAllText, TEXT("ApplyAllButton"), 300.0f, 72.0f, FMargin());
	ApplyAllButton->SetBackgroundColor(SelectedButtonTint);
	ExitButton = AddTextButton(BottomRow, ExitText, TEXT("ExitButton"), 240.0f, 72.0f, Gap);
	ExitButton->SetBackgroundColor(ExitButtonColor);
}

void UNF_TrinketCustomizeWidget::SetButtonShown(UButton* Button, const bool bShown)
{
	// 버튼은 SizeBox 안에 있으므로 SizeBox째로 숨겨야 줄 간격이 남지 않는다.
	if (Button == nullptr)
		return;
	UWidget* Target = Button->GetParent() ? static_cast<UWidget*>(Button->GetParent()) : static_cast<UWidget*>(Button);
	Target->SetVisibility(bShown ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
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
	Button->SetBackgroundColor(NormalButtonTint);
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

UButton* UNF_TrinketCustomizeWidget::AddListButton(UPanelWidget* Parent, const FText& Text, const FMargin SlotPadding)
{
	if (EntryWidgetClass == nullptr)
	{
		return AddTextButton(Parent, Text, NAME_None, 280.0f, 56.0f, SlotPadding);
	}

	UNF_TrinketCustomizeEntryWidget* Entry = CreateWidget<UNF_TrinketCustomizeEntryWidget>(this, EntryWidgetClass);
	if (Entry == nullptr || Entry->GetButton() == nullptr)
	{
		return nullptr;
	}
	Entry->SetLabel(Text);
	if (UVerticalBoxSlot* BoxSlot = Cast<UVerticalBoxSlot>(Parent->AddChild(Entry)))
	{
		BoxSlot->SetPadding(SlotPadding);
		BoxSlot->SetHorizontalAlignment(HAlign_Left);
	}
	return Entry->GetButton();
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
