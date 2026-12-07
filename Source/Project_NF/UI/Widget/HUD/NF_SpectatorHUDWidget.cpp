#include "UI/Widget/HUD/NF_SpectatorHUDWidget.h"

#include "AbilitySystemComponent.h"
#include "Components/Widget.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "MVVMSubsystem.h"
#include "MVVMViewModelBase.h"
#include "Player/State/NF_PlayerState.h"
#include "UI/Data/Struct/NF_ViewModelContext.h"
#include "UI/System/NF_ViewModelSubsystem.h"
#include "UI/ViewModel/GamePlay/NF_KillFeedViewModel.h"
#include "UI/ViewModel/Status/NF_DeathStatusViewModel.h"
#include "UI/ViewModel/Status/NF_PlayerStatusViewModel.h"
#include "UI/Widget/Status/NF_PlayerStatusWidget.h"
#include "View/MVVMView.h"

namespace
{
    // 기존 GameHUD 자식 위젯과 같은 Manual MVVM 슬롯 이름
    const FName SpectatorViewModelSlot(TEXT("ViewModel"));

    void AssignSpectatorViewModel(UUserWidget* Widget,UMVVMViewModelBase* ViewModel)
    {
        if (!IsValid(Widget)) return;

        UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(Widget);
        if (!IsValid(View))
        {
            if (IsValid(ViewModel))
            {
                UE_LOG(LogTemp, Error,TEXT("[NF SpectatorHUD] %s에 MVVM View가 없습니다."),*Widget->GetName());
            }
            return;
        }

        TScriptInterface<INotifyFieldValueChanged> Interface;
        if (IsValid(ViewModel))
        {
            Interface.SetObject(ViewModel);
            Interface.SetInterface(ViewModel);
        }

        if (!View->SetViewModel(SpectatorViewModelSlot, Interface)&& IsValid(ViewModel))
        {
            UE_LOG(LogTemp, Error,TEXT("[NF SpectatorHUD] %s의 Manual 슬롯 'ViewModel'을 확인하세요."),*Widget->GetName());
        }
    }
}

void UNF_SpectatorHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();

    TargetStatusVM = NewObject<UNF_PlayerStatusViewModel>(this);
    DeathStatusVM = NewObject<UNF_DeathStatusViewModel>(this);

    AssignSpectatorViewModel(SpectatorHeaderWidget.Get(), TargetStatusVM.Get());
    AssignSpectatorViewModel(PlayerStatusWidget.Get(), TargetStatusVM.Get());
    AssignSpectatorViewModel(DeathStatusWidget.Get(), DeathStatusVM.Get());

    if (const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer())
    {
        if (UNF_ViewModelSubsystem* Subsystem = LocalPlayer->GetSubsystem<UNF_ViewModelSubsystem>())
        {
            AssignSpectatorViewModel(KillFeedWidget.Get(), Subsystem->GetKillFeedViewModel());
        }
    }

    SetTargetVisible(false);
    RefreshSpectator();
}

void UNF_SpectatorHUDWidget::NativeDestruct()
{
    AssignSpectatorViewModel(SpectatorHeaderWidget.Get(), nullptr);
    AssignSpectatorViewModel(PlayerStatusWidget.Get(), nullptr);
    AssignSpectatorViewModel(DeathStatusWidget.Get(), nullptr);
    AssignSpectatorViewModel(KillFeedWidget.Get(), nullptr);

    ClearTarget();

    if (IsValid(DeathStatusVM)){DeathStatusVM->DeinitializeViewModel();}

    BoundViewerState.Reset();
    DeathStatusVM = nullptr;
    TargetStatusVM = nullptr;

    Super::NativeDestruct();
}

void UNF_SpectatorHUDWidget::RefreshSpectator()
{
    APlayerController* Controller = GetOwningPlayer();
    ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();

    if (!IsValid(Controller) || !IsValid(LocalPlayer)|| !IsValid(DeathStatusVM) || !IsValid(TargetStatusVM))
    {
        ClearTarget();
        return;
    }

    APlayerState* ViewerState = Controller->GetPlayerState<APlayerState>();

    if (!DeathStatusVM->IsViewModelInitialized()|| BoundViewerState.Get() != ViewerState)
    {
        FNF_ViewModelContext ViewerContext;
        ViewerContext.LocalPlayer = LocalPlayer;
        ViewerContext.PlayerController = Controller;
        ViewerContext.PlayerState = ViewerState;

        DeathStatusVM->UpdateViewModelContext(ViewerContext);
        BoundViewerState = ViewerState;
    }

    APawn* TargetPawn = Cast<APawn>(Controller->GetViewTarget());

    if (!IsValid(ViewerState) || !IsValid(TargetPawn)|| TargetPawn->IsActorBeingDestroyed()|| TargetPawn == Controller->GetPawn())
    {
        ClearTarget();
        return;
    }

    ANF_PlayerState* TargetState = TargetPawn->GetPlayerState<ANF_PlayerState>();
    if (!IsValid(TargetState) || TargetState == ViewerState)
    {
        ClearTarget();
        return;
    }

    UAbilitySystemComponent* TargetASC = TargetState->GetAbilitySystemComponent();
    const FString TargetName = TargetState->GetPlayerName();

    if (!IsValid(TargetASC) || TargetState->GetNFTeamID() <= 0|| TargetName.IsEmpty())
    {
        ClearTarget();
        return;
    }

    if (BoundTargetPawn.Get() == TargetPawn&& BoundTargetState.Get() == TargetState&& 
        BoundTargetASC.Get() == TargetASC&& BoundTargetName == TargetName) return;
    
    FNF_ViewModelContext TargetContext;
    TargetContext.LocalPlayer = LocalPlayer;
    TargetContext.PlayerController = Controller;
    TargetContext.PlayerState = TargetState;
    TargetContext.Pawn = TargetPawn;
    TargetContext.AbilitySystemComponent = TargetASC;

    TargetStatusVM->UpdateViewModelContext(TargetContext);

    BoundTargetPawn = TargetPawn;
    BoundTargetState = TargetState;
    BoundTargetASC = TargetASC;
    BoundTargetName = TargetName;

    SetTargetVisible(true);
}

void UNF_SpectatorHUDWidget::ClearTarget()
{
    if (IsValid(TargetStatusVM) && TargetStatusVM->IsViewModelInitialized())
    {
        TargetStatusVM->DeinitializeViewModel();
    }

    BoundTargetPawn.Reset();
    BoundTargetState.Reset();
    BoundTargetASC.Reset();
    BoundTargetName.Reset();

    SetTargetVisible(false);
}

void UNF_SpectatorHUDWidget::SetTargetVisible(bool bVisible)
{
    if (!IsValid(TargetPanel) || !IsValid(WaitingForTargetText)) return;

    if (bVisible)
    {
        TargetPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
        WaitingForTargetText->SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    TargetPanel->SetVisibility(ESlateVisibility::Collapsed);
    WaitingForTargetText->SetVisibility(ESlateVisibility::HitTestInvisible);
}