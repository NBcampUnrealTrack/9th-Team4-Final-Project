#include "NF_UIManagerSubsystem.h"

#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Templates/UnrealTemplate.h"
#include "UI/Widget/HUD/NF_UIRootWidget.h"
#include "UI/Widget/Match/NF_MatchResultWidget.h"
#include "UI/Widget/Setting/NF_OptionsWidget.h"
#include "Core/Gamemodes/NF_GameState.h"
#include "GameFramework/PlayerState.h"
#include "UI/Widget/BuildShop/NF_BuildShopScreenWidget.h"
#include "UI/Widget/HUD/NF_GameHUDWidget.h"
#include "UI/Widget/HUD/NF_SpectatorHUDWidget.h"
#include "Common/Data/Interface/NF_UIFadeInterface.h"

void UNF_UIManagerSubsystem::Deinitialize()
{
	TGuardValue<bool> Guard(bChangingUI, true);
	ResetUI();
	Super::Deinitialize();
}

void UNF_UIManagerSubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	TGuardValue<bool> Guard(bChangingUI, true);
	ResetUI();
	Super::PlayerControllerChanged(NewPlayerController);
	
	ApplyInputMode(NewPlayerController);
}

bool UNF_UIManagerSubsystem::IsCrosshairBlockingScreenOpen() const
{
	for (const FNF_ScreenEntry& Entry : ScreenStack)
	{
		if (DoesScreenBlockCrosshair(Entry.Widget.Get())) {return true;}
	}

	for (const TObjectPtr<UUserWidget>& Widget : ModalStack)
	{
		if (DoesScreenBlockCrosshair(Widget.Get())) {return true;}
	}

	return false;
}

void UNF_UIManagerSubsystem::StartMatchHUD(TSubclassOf<UNF_GameHUDWidget> InGameHUDClass,
	TSubclassOf<UNF_SpectatorHUDWidget> InSpectatorHUDClass)
{
	if (!InGameHUDClass || !EnsureRoot()) return;

	StopMatchHUD();

	// 관전 WBP 지정 누락 시 기존 게임 HUD는 사용
	if (!InSpectatorHUDClass)
	{
		UE_LOG(LogTemp, Error,TEXT("[NF HUD] PlayerController DataAsset에 SpectatorHUDClass를 지정하세요."));
		SetHUD(InGameHUDClass);
		return;
	}

	MatchGameHUDClass = InGameHUDClass;
	MatchSpectatorHUDClass = InSpectatorHUDClass;

	UWorld* World = TimerWorld.Get();
	if (!IsValid(World)) return;

	World->GetTimerManager().SetTimer(
		MatchHUDRefreshTimer,
		this,
		&ThisClass::RefreshMatchHUD,
		0.1f,
		true);

	RefreshMatchHUD();
}

bool UNF_UIManagerSubsystem::EnsureRoot()
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (!IsValid(LocalPlayer)){return false;}
	
	UWorld* World = LocalPlayer->GetWorld();
	if (!IsValid(World) || World->GetNetMode() == NM_DedicatedServer){return false;}
	
	APlayerController* Controller = LocalPlayer->GetPlayerController(World);
	if (!IsValid(Controller) || !Controller->IsLocalController()){return false;}
	
	if (IsValid(RootWidget) && OwningController.Get() == Controller && TimerWorld.Get() == World){return true;}

	ResetUI();
	UNF_UIRootWidget* NewRoot = CreateWidget<UNF_UIRootWidget>(Controller, UNF_UIRootWidget::StaticClass());
	if (!IsValid(NewRoot) || !NewRoot->AddToPlayerScreen(0)){return false;}
	
	RootWidget = NewRoot;
	OwningController = Controller;
	TimerWorld = World;
	return true;
}

UUserWidget* UNF_UIManagerSubsystem::CreateManagedWidget(TSubclassOf<UUserWidget> WidgetClass)
{
	if (!WidgetClass || WidgetClass->HasAnyClassFlags(CLASS_Abstract) || !EnsureRoot()){return nullptr;}
	// 옵션창은 Blueprint에서 직접 PushScreen/PushModal로 열 수도 있다.
	if (WidgetClass->IsChildOf(UNF_OptionsWidget::StaticClass()) && !CanOpenGameplayScreen()){return nullptr;}
	
	return CreateWidget<UUserWidget>(OwningController.Get(), WidgetClass);
}

void UNF_UIManagerSubsystem::AddToLayer(UOverlay* Layer, UUserWidget* Widget)
{
	check(IsValid(Layer) && IsValid(Widget));
	UOverlaySlot* LayerSlot = Layer->AddChildToOverlay(Widget);
	LayerSlot->SetHorizontalAlignment(HAlign_Fill);
	LayerSlot->SetVerticalAlignment(VAlign_Fill);
}

UUserWidget* UNF_UIManagerSubsystem::SetHUD(TSubclassOf<UUserWidget> WidgetClass)
{
	if (bChangingUI || !WidgetClass){return nullptr;}
	
	TGuardValue<bool> Guard(bChangingUI, true);
	if (!EnsureRoot()){return nullptr;}
	
	if (IsValid(HUDWidget) && HUDWidget->GetClass() == WidgetClass.Get()){return HUDWidget.Get();}
	
	UUserWidget* NewHUD = CreateManagedWidget(WidgetClass);
	if (!IsValid(NewHUD)){return nullptr;}
	
	UUserWidget* PreviousHUD = HUDWidget.Get();
	HUDWidget = NewHUD;
	
	if (IsValid(PreviousHUD))
	{
		FadeOutAndRemove(PreviousHUD);
	}
	AddToLayer(RootWidget->GetHUDLayer(), NewHUD);
	FadeInWidget(NewHUD);
	return NewHUD;
}

UUserWidget* UNF_UIManagerSubsystem::PushScreen(TSubclassOf<UUserWidget> WidgetClass, const ENF_ScreenInputMode InputMode,
	const bool bAllowUserClose)
{
	if (bChangingUI){return nullptr;}
	
	TGuardValue<bool> Guard(bChangingUI, true);
	
	UUserWidget* Widget = CreateManagedWidget(WidgetClass);
	if (!IsValid(Widget)){return nullptr;}
	
	Widget->SetIsFocusable(true);
	Widget->SetVisibility(ESlateVisibility::Collapsed);
	FNF_ScreenEntry& Entry = ScreenStack.AddDefaulted_GetRef();
	Entry.Widget = Widget;
	Entry.InputMode = InputMode;
	Entry.bAllowUserClose = bAllowUserClose;
	AddToLayer(RootWidget->GetScreenLayer(), Widget);
	RefreshPresentation();
	return Widget;
}

UUserWidget* UNF_UIManagerSubsystem::PushModal(TSubclassOf<UUserWidget> WidgetClass)
{
	if (bChangingUI){return nullptr;}
	
	TGuardValue<bool> Guard(bChangingUI, true);
	UUserWidget* Widget = CreateManagedWidget(WidgetClass);
	if (!IsValid(Widget)){return nullptr;}
	
	Widget->SetIsFocusable(true);
	Widget->SetVisibility(ESlateVisibility::Collapsed);
	ModalStack.Add(Widget);
	AddToLayer(RootWidget->GetModalLayer(), Widget);
	RefreshPresentation();
	return Widget;
}

UUserWidget* UNF_UIManagerSubsystem::AddOverlay(TSubclassOf<UUserWidget> WidgetClass, const float Lifetime)
{
	if (bChangingUI || !FMath::IsFinite(Lifetime)){return nullptr;}
	
	TGuardValue<bool> Guard(bChangingUI, true);
	UUserWidget* Widget = CreateManagedWidget(WidgetClass);
	if (!IsValid(Widget)){return nullptr;}
	
	FNF_OverlayEntry& Entry = OverlayEntries.AddDefaulted_GetRef();
	Entry.Widget = Widget;
	if (Lifetime > 0.0f)
	{
		// Lifetime 시점에 완전히 사라지도록 페이드아웃 시간만큼 먼저 제거를 시작한다.
		const float RemoveDelay = FMath::Max(Lifetime - GetFadeDuration(Widget, false), KINDA_SMALL_NUMBER);
		TWeakObjectPtr<UUserWidget> WeakWidget = Widget;
		FTimerDelegate ExpireDelegate = FTimerDelegate::CreateWeakLambda(this, [this, WeakWidget]()
		{
			RemoveWidget(WeakWidget.Get());
		});
		TimerWorld->GetTimerManager().SetTimer(Entry.LifetimeTimer, ExpireDelegate, RemoveDelay, false);
	}
	AddToLayer(RootWidget->GetOverlayLayer(), Widget);
	FadeInWidget(Widget);
	return Widget;
}

bool UNF_UIManagerSubsystem::RemoveWidget(UUserWidget* Widget)
{
	if (bChangingUI || !IsValid(Widget)){return false;}
	
	TGuardValue<bool> Guard(bChangingUI, true);
	return RemoveWidgetInternal(Widget);
}

bool UNF_UIManagerSubsystem::RemoveWidgetInternal(UUserWidget* Widget)
{
	// 관리 목록에서는 즉시 빼서 입력/스택 상태가 바로 갱신되게 하고, 화면에서는 페이드아웃 후 제거한다.
	if (HUDWidget.Get() == Widget)
	{
		HUDWidget = nullptr;
		FadeOutAndRemove(Widget);
		return true;
	}
	
	const int32 ScreenIndex = ScreenStack.IndexOfByPredicate(
		[Widget](const FNF_ScreenEntry& Entry) { return Entry.Widget.Get() == Widget; });
	
	if (ScreenIndex != INDEX_NONE)
	{
		ScreenStack.RemoveAt(ScreenIndex);
		FadeOutAndRemove(Widget);
		RefreshPresentation();
		return true;
	}
	
	const int32 ModalIndex = ModalStack.IndexOfByPredicate(
		[Widget](const TObjectPtr<UUserWidget>& Entry) { return Entry.Get() == Widget; });
	
	if (ModalIndex != INDEX_NONE)
	{
		ModalStack.RemoveAt(ModalIndex);
		FadeOutAndRemove(Widget);
		RefreshPresentation();
		return true;
	}
	
	const int32 OverlayIndex = OverlayEntries.IndexOfByPredicate(
		[Widget](const FNF_OverlayEntry& Entry) { return Entry.Widget.Get() == Widget; });
	
	if (OverlayIndex != INDEX_NONE)
	{
		ClearOverlayTimer(OverlayEntries[OverlayIndex]);
		OverlayEntries.RemoveAt(OverlayIndex);
		FadeOutAndRemove(Widget);
		return true;
	}
	
	return false;
}

UUserWidget* UNF_UIManagerSubsystem::GetTopInteractiveWidget() const
{
	if (!ModalStack.IsEmpty())
	{
		return ModalStack.Last().Get();
	}
	if (!ScreenStack.IsEmpty())
	{
		return ScreenStack.Last().Widget.Get();
	}
	return nullptr;
}

bool UNF_UIManagerSubsystem::CloseTop()
{
	if (bChangingUI){return false;}
	if (!ModalStack.IsEmpty())
	{
		return RemoveWidget(ModalStack.Last().Get());
	}
	if (ScreenStack.IsEmpty() || !ScreenStack.Last().bAllowUserClose){return false;}
	return RemoveWidget(ScreenStack.Last().Widget.Get());
}

bool UNF_UIManagerSubsystem::CanOpenGameplayScreen() const
{
	const UWorld* World = GetWorld();
	if (!IsValid(World)){return false;}
	const ANF_GameState* GameState = World->GetGameState<ANF_GameState>();
	if (IsValid(GameState) && GameState->GetMatchPhase() == ENF_MatchPhase::Finished){return false;}
	for (const FNF_ScreenEntry& Entry : ScreenStack)
	{
		if (IsValid(Entry.Widget) && Entry.Widget->IsA<UNF_MatchResultWidget>()){return false;}
	}
	return true;
}

UNF_MatchResultWidget* UNF_UIManagerSubsystem::ShowMatchResult(
	TSubclassOf<UNF_MatchResultWidget> WidgetClass, const FNF_MatchResult& Result, const int32 LocalTeamId)
{
	if (bChangingUI || !WidgetClass || WidgetClass->HasAnyClassFlags(CLASS_Abstract) ||
		Result.Outcome == ENF_MatchOutcome::None){return nullptr;}
	if (!EnsureRoot()){return nullptr;}
	for (const FNF_ScreenEntry& Entry : ScreenStack)
	{
		if (UNF_MatchResultWidget* Existing = Cast<UNF_MatchResultWidget>(Entry.Widget.Get()))
		{
			Existing->ApplyResult(Result, LocalTeamId);
			return Existing;
		}
	}
	ClearTransientUI();
	UNF_MatchResultWidget* Widget = Cast<UNF_MatchResultWidget>(
		PushScreen(WidgetClass, ENF_ScreenInputMode::UIOnly, false));
	if (IsValid(Widget))
	{
		Widget->ApplyResult(Result, LocalTeamId);
	}
	return Widget;
}

bool UNF_UIManagerSubsystem::IsGameplayInputBlocked() const
{
	return !ScreenStack.IsEmpty() || !ModalStack.IsEmpty();
}

void UNF_UIManagerSubsystem::RefreshPresentation()
{
	if (!IsValid(RootWidget))return;
	
	for (int32 Index = 0; Index < ScreenStack.Num(); ++Index)
	{
		ESlateVisibility Visibility = ESlateVisibility::Collapsed;
		if (Index == ScreenStack.Num() - 1)
		{
			Visibility = ESlateVisibility::SelfHitTestInvisible;
		}
		UUserWidget* ScreenWidget = ScreenStack[Index].Widget.Get();
		const bool bReveal = ScreenWidget->GetVisibility() == ESlateVisibility::Collapsed &&
			Visibility != ESlateVisibility::Collapsed;
		ScreenWidget->SetVisibility(Visibility);
		// 새로 열리거나 위 화면이 닫혀 다시 드러날 때 페이드인
		if (bReveal) {FadeInWidget(ScreenWidget);}
	}
	for (int32 Index = 0; Index < ModalStack.Num(); ++Index)
	{
		ESlateVisibility Visibility = ESlateVisibility::Collapsed;
		if (Index == ModalStack.Num() - 1)
		{
			Visibility = ESlateVisibility::SelfHitTestInvisible;
		}
		UUserWidget* ModalWidget = ModalStack[Index].Get();
		const bool bReveal = ModalWidget->GetVisibility() == ESlateVisibility::Collapsed &&
			Visibility != ESlateVisibility::Collapsed;
		ModalWidget->SetVisibility(Visibility);
		if (bReveal) {FadeInWidget(ModalWidget);}
	}
	ESlateVisibility ScreenVisibility = ESlateVisibility::SelfHitTestInvisible;
	if (!ModalStack.IsEmpty())
	{
		ScreenVisibility = ESlateVisibility::HitTestInvisible;
	}
	RootWidget->GetScreenLayer()->SetVisibility(ScreenVisibility);
	ApplyInputMode();
	OnInteractiveScreensChanged.Broadcast();
}

void UNF_UIManagerSubsystem::ApplyInputMode()
{
	ApplyInputMode(OwningController.Get());
}

void UNF_UIManagerSubsystem::ApplyInputMode(APlayerController* Controller)
{
	if (!IsValid(Controller) || !Controller->IsLocalController())return;
	UUserWidget* InputWidget = GetTopInteractiveWidget();
	if (!IsValid(InputWidget))
	{
		FInputModeGameOnly InputMode;
		Controller->bShowMouseCursor = false;
		Controller->SetInputMode(InputMode);
		return;
	}
	Controller->bShowMouseCursor = true;
	if (!ModalStack.IsEmpty() || ScreenStack.Last().InputMode == ENF_ScreenInputMode::UIOnly)
	{
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(InputWidget->TakeWidget());
		Controller->SetInputMode(InputMode);
	}
	else
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetWidgetToFocus(InputWidget->TakeWidget());
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Controller->SetInputMode(InputMode);
	}
}

void UNF_UIManagerSubsystem::RefreshMatchHUD()
{
	UWorld* World = TimerWorld.Get();
	APlayerController* Controller = OwningController.Get();

	if (!IsValid(World) || !IsValid(Controller) || !Controller->IsLocalController()) return;

	ANF_GameState* GameState = World->GetGameState<ANF_GameState>();

	if (IsValid(GameState) && GameState->GetMatchPhase() == ENF_MatchPhase::Finished)
	{
		if (UUserWidget* CurrentHUD = GetHUD())
		{
			if (!RemoveWidget(CurrentHUD)) return;
		}

		StopMatchHUD();
		return;
	}

	APlayerState* ViewerState = Controller->GetPlayerState<APlayerState>();
	FNF_PlayerRespawnState RespawnState;

	if (!IsValid(GameState) || !IsValid(ViewerState)|| !GameState->GetPlayerRespawnState(ViewerState, RespawnState))
	{
		if (!IsValid(GetHUD()))
		{
			SetHUD(MatchGameHUDClass);
		}
		return;
	}

	switch (RespawnState.PawnState)
	{
	case ENF_PlayerPawnState::RespawnPending:
	case ENF_PlayerPawnState::Eliminated:
		{
			UNF_SpectatorHUDWidget* SpectatorHUD =Cast<UNF_SpectatorHUDWidget>(SetHUD(MatchSpectatorHUDClass));

			if (IsValid(SpectatorHUD)) {SpectatorHUD->RefreshSpectator();}
			break;
		}

	case ENF_PlayerPawnState::Active:
	case ENF_PlayerPawnState::InitialSpawnPending:
		SetHUD(MatchGameHUDClass);
		break;

	case ENF_PlayerPawnState::Unknown:
	default:
		if (!IsValid(GetHUD())) {SetHUD(MatchGameHUDClass);}
		break;
	}
}

void UNF_UIManagerSubsystem::StopMatchHUD()
{
	if (UWorld* World = TimerWorld.Get())
	{
		World->GetTimerManager().ClearTimer(MatchHUDRefreshTimer);
	}

	MatchHUDRefreshTimer.Invalidate();
	MatchGameHUDClass = nullptr;
	MatchSpectatorHUDClass = nullptr;
}

void UNF_UIManagerSubsystem::ClearOverlayTimer(FNF_OverlayEntry& Entry)
{
	if (UWorld* World = TimerWorld.Get())
	{
		World->GetTimerManager().ClearTimer(Entry.LifetimeTimer);
	}
	Entry.LifetimeTimer.Invalidate();
}

void UNF_UIManagerSubsystem::ClearTransientUIInternal(const bool bAnimate)
{
	for (FNF_OverlayEntry& Entry : OverlayEntries)
	{
		ClearOverlayTimer(Entry);
	}

	TArray<UUserWidget*> Closing;
	if (bAnimate)
	{
		for (const FNF_ScreenEntry& Entry : ScreenStack) {Closing.Add(Entry.Widget.Get());}
		for (const TObjectPtr<UUserWidget>& Widget : ModalStack) {Closing.Add(Widget.Get());}
		for (const FNF_OverlayEntry& Entry : OverlayEntries) {Closing.Add(Entry.Widget.Get());}
	}

	// 콜백이 발생하기 전에 관리 상태를 비운다. 실제 위젯은 Root가 소유한다.
	ScreenStack.Reset();
	ModalStack.Reset();
	OverlayEntries.Reset();

	if (bAnimate)
	{
		for (UUserWidget* Widget : Closing)
		{
			// 이미 Collapsed인 아래 화면은 보이지 않으므로 바로 제거된다.
			FadeOutAndRemove(Widget);
		}
		return;
	}

	if (IsValid(RootWidget))
	{
		RootWidget->GetModalLayer()->ClearChildren();
		RootWidget->GetScreenLayer()->ClearChildren();
		RootWidget->GetOverlayLayer()->ClearChildren();
	}
}

void UNF_UIManagerSubsystem::ClearTransientUI()
{
	if (bChangingUI)return;
	
	TGuardValue<bool> Guard(bChangingUI, true);
	ClearTransientUIInternal(true);
	RefreshPresentation();
}

void UNF_UIManagerSubsystem::ResetUI()
{
	StopMatchHUD();
	const bool bHadInteractiveUI = IsGameplayInputBlocked();
	// Controller 교체/종료는 즉시 정리한다. 진행 중인 페이드도 함께 버린다.
	CancelAllFades();
	ClearTransientUIInternal(false);
	// 이전 Controller의 UI 입력만 복구한다. HUD/Overlay만 있었다면 입력을 건드리지 않는다.
	if (bHadInteractiveUI) {ApplyInputMode();}
	HUDWidget = nullptr;
	if (IsValid(RootWidget))
	{
		RootWidget->GetHUDLayer()->ClearChildren();
		RootWidget->RemoveFromParent();
		RootWidget = nullptr;
	}
	OwningController.Reset();
	TimerWorld.Reset();
}

bool UNF_UIManagerSubsystem::DoesScreenBlockCrosshair(const UUserWidget* Widget) const
{
	if (!IsValid(Widget)){return false;}

	return Widget->IsA<UNF_OptionsWidget>() ||Widget->IsA<UNF_BuildShopScreenWidget>();
}

float UNF_UIManagerSubsystem::GetFadeDuration(UUserWidget* Widget, const bool bFadeIn)
{
	float Duration = -1.0f;
	if (IsValid(Widget) && Widget->Implements<UNF_UIFadeInterface>())
	{
		Duration = bFadeIn
			? INF_UIFadeInterface::Execute_GetUIFadeInDuration(Widget)
			: INF_UIFadeInterface::Execute_GetUIFadeOutDuration(Widget);
	}
	if (Duration < 0.0f)
	{
		Duration = bFadeIn ? DefaultFadeInDuration : DefaultFadeOutDuration;
	}
	return Duration;
}

void UNF_UIManagerSubsystem::FadeInWidget(UUserWidget* Widget)
{
	if (!IsValid(Widget)) return;

	// 진행 중인 페이드가 없을 때만 투명에서 시작한다.
	const bool bAlreadyFading = ActiveFades.ContainsByPredicate(
		[Widget](const FNF_WidgetFade& Fade) { return Fade.Widget.Get() == Widget; });
	if (!bAlreadyFading)
	{
		Widget->SetRenderOpacity(0.0f);
	}
	StartFade(Widget, 1.0f, GetFadeDuration(Widget, true), false);
}

void UNF_UIManagerSubsystem::FadeOutAndRemove(UUserWidget* Widget)
{
	if (!IsValid(Widget)) return;

	// 이미 떨어진 위젯은 할 일이 없다.
	if (Widget->GetParent() == nullptr) return;

	// 보이지 않는 위젯은 기다릴 필요가 없다.
	if (Widget->GetVisibility() == ESlateVisibility::Collapsed || Widget->GetVisibility() == ESlateVisibility::Hidden)
	{
		StartFade(Widget, 0.0f, 0.0f, true);
		return;
	}

	// 사라지는 동안 클릭/포커스를 받지 않게 한다.
	Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
	StartFade(Widget, 0.0f, GetFadeDuration(Widget, false), true);
}

void UNF_UIManagerSubsystem::StartFade(UUserWidget* Widget, const float TargetOpacity, const float Duration,
	const bool bRemoveWhenDone)
{
	ActiveFades.RemoveAll([Widget](const FNF_WidgetFade& Fade) { return Fade.Widget.Get() == Widget; });

	UWorld* World = TimerWorld.Get();
	if (Duration <= KINDA_SMALL_NUMBER || !IsValid(World))
	{
		Widget->SetRenderOpacity(TargetOpacity);
		if (bRemoveWhenDone)
		{
			Widget->RemoveFromParent();
		}
		return;
	}

	FNF_WidgetFade& Fade = ActiveFades.AddDefaulted_GetRef();
	Fade.Widget = Widget;
	Fade.TargetOpacity = TargetOpacity;
	Fade.Speed = 1.0f / Duration;
	Fade.bRemoveWhenDone = bRemoveWhenDone;

	FTimerManager& TimerManager = World->GetTimerManager();
	if (!TimerManager.IsTimerActive(FadeTimer))
	{
		LastFadeTime = World->GetRealTimeSeconds();
		TimerManager.SetTimer(FadeTimer, this, &ThisClass::TickFades, 1.0f / 60.0f, true);
	}
}

void UNF_UIManagerSubsystem::TickFades()
{
	UWorld* World = TimerWorld.Get();
	if (!IsValid(World))
	{
		ActiveFades.Reset();
		return;
	}

	const double Now = World->GetRealTimeSeconds();
	const float DeltaTime = static_cast<float>(Now - LastFadeTime);
	LastFadeTime = Now;

	TArray<UUserWidget*> FinishedRemovals;
	for (int32 Index = ActiveFades.Num() - 1; Index >= 0; --Index)
	{
		FNF_WidgetFade& Fade = ActiveFades[Index];
		UUserWidget* Widget = Fade.Widget.Get();
		if (!IsValid(Widget))
		{
			ActiveFades.RemoveAtSwap(Index);
			continue;
		}

		const float Opacity = FMath::FInterpConstantTo(Widget->GetRenderOpacity(), Fade.TargetOpacity, DeltaTime, Fade.Speed);
		Widget->SetRenderOpacity(Opacity);
		if (!FMath::IsNearlyEqual(Opacity, Fade.TargetOpacity)) continue;

		if (Fade.bRemoveWhenDone)
		{
			FinishedRemovals.Add(Widget);
		}
		ActiveFades.RemoveAtSwap(Index);
	}

	if (!FinishedRemovals.IsEmpty())
	{
		// 제거 콜백에서 UIManager를 다시 호출해도 기존 제거 경로와 같게 막는다.
		TGuardValue<bool> Guard(bChangingUI, true);
		for (UUserWidget* Widget : FinishedRemovals)
		{
			Widget->RemoveFromParent();
		}
	}

	if (ActiveFades.IsEmpty())
	{
		World->GetTimerManager().ClearTimer(FadeTimer);
	}
}

void UNF_UIManagerSubsystem::CancelAllFades()
{
	if (UWorld* World = TimerWorld.Get())
	{
		World->GetTimerManager().ClearTimer(FadeTimer);
	}
	FadeTimer.Invalidate();
	ActiveFades.Reset();
}
