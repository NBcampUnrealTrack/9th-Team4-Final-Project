#include "NF_DownedStatusComponent.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Player/State/NF_PlayerState.h"
#include "TimerManager.h"
#include "Player/Data/DataAsset/NF_DownedStatusDataAsset.h"
#include "UI/Data/Struct/NF_ViewModelContext.h"
#include "UI/ViewModel/Status/NF_DownedStatusViewModel.h"
#include "UI/Widget/Status/NF_DownedStatusWidget.h"

UNF_DownedStatusComponent::UNF_DownedStatusComponent()
{
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
}

void UNF_DownedStatusComponent::OnRegister()
{
    ApplyDataAssetSettings();
    Super::OnRegister();
}

void UNF_DownedStatusComponent::ApplyDataAssetSettings()
{
    if (GetNetMode() == NM_DedicatedServer || !IsValid(DownedStatusDataAsset))
    {
        SetWidgetClass(nullptr);
        SetVisibility(false);
        return;
    }

    bOnlyShowDownedHealthToTeam = DownedStatusDataAsset->bOnlyShowDownedHealthToTeam;
    
    //플레이어 담당자가 직접 디자인하도록 제거 ㅇㅅㅇ
    //SetWidgetSpace(DownedStatusDataAsset->Space);
    
    // SetDrawSize(FVector2D(
    //     FMath::Max(1.0, DownedStatusDataAsset->DrawSize.X),
    //     FMath::Max(1.0, DownedStatusDataAsset->DrawSize.Y)));
    //
    // SetPivot(FVector2D(
    //     FMath::Clamp(DownedStatusDataAsset->Pivot.X, 0.0, 1.0),
    //     FMath::Clamp(DownedStatusDataAsset->Pivot.Y, 0.0, 1.0)));
    //
    // SetRelativeTransform(DownedStatusDataAsset->RelativeTransform);

    SetDrawAtDesiredSize(false);
    SetOnlyOwnerSee(false);
    SetOwnerNoSee(false);
    SetWidgetClass(DownedStatusDataAsset->DownedWidgetClass);
    SetVisibility(DownedStatusDataAsset->DownedWidgetClass.Get() != nullptr);
    
    SetDrawSize(FVector2D(FMath::Max(1.0, DownedStatusDataAsset->DrawSize.X),FMath::Max(1.0, DownedStatusDataAsset->DrawSize.Y)));

    SetDrawAtDesiredSize(DownedStatusDataAsset->bDrawAtDesiredSize);
}

void UNF_DownedStatusComponent::BeginPlay()
{
    ApplyDataAssetSettings();

    if (GetNetMode() == NM_DedicatedServer)
    {
        SetWidgetClass(nullptr);
        SetVisibility(false);
        Super::BeginPlay();
        SetComponentTickEnabled(false);
        return;
    }

    Super::BeginPlay();

    if (!IsValid(DownedStatusDataAsset) || !DownedStatusDataAsset->DownedWidgetClass)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[DownedUI] %s: DownedStatusDataAsset 또는 DownedWidgetClass를 설정해야 합니다."),
            *GetNameSafe(GetOwner()));
        SetComponentTickEnabled(false);
        return;
    }

    ViewModel = NewObject<UNF_DownedStatusViewModel>(this);
    InitWidget();
    RefreshPresentation();

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            RefreshTimerHandle,
            this, &ThisClass::RefreshPresentation,
            0.2f,
            true
            );
    }
}

void UNF_DownedStatusComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(RefreshTimerHandle);
    }

    if (UNF_DownedStatusWidget* DownedWidget = BoundWidget.Get())
    {
        DownedWidget->SetDownedViewModel(nullptr);
    }
    BoundWidget.Reset();

    if (IsValid(ViewModel))
    {
        ViewModel->DeinitializeViewModel();
        ViewModel = nullptr;
    }

    Super::EndPlay(EndPlayReason);
}

void UNF_DownedStatusComponent::SetOnlyShowDownedHealthToTeam(bool bNewValue)
{
    bOnlyShowDownedHealthToTeam = bNewValue;
    if (HasBegunPlay() && GetNetMode() != NM_DedicatedServer)
    {
        RefreshPresentation();
    }
}

bool UNF_DownedStatusComponent::CanLocalPlayerSee(
    const ANF_PlayerState* LocalPlayerState, const ANF_PlayerState* TargetPlayerState) const
{
    if (!IsValid(LocalPlayerState) || !IsValid(TargetPlayerState)) return false;
    if (!bOnlyShowDownedHealthToTeam) return true;
    if (LocalPlayerState == TargetPlayerState) return true;

    const int32 LocalTeamID = LocalPlayerState->GetNFTeamID();
    const int32 TargetTeamID = TargetPlayerState->GetNFTeamID();
    if (LocalTeamID == INDEX_NONE || TargetTeamID == INDEX_NONE) return false;

    return LocalTeamID == TargetTeamID;
}

void UNF_DownedStatusComponent::RefreshPresentation()
{
    if (!IsValid(ViewModel)) return;

    APawn* TargetPawn = Cast<APawn>(GetOwner());
    ANF_PlayerState* TargetPlayerState = nullptr;
    if (IsValid(TargetPawn))
    {
        TargetPlayerState = TargetPawn->GetPlayerState<ANF_PlayerState>();
    }

    APlayerController* LocalController = UGameplayStatics::GetPlayerController(this, 0);
    ANF_PlayerState* LocalPlayerState = nullptr;
    if (IsValid(LocalController))
    {
        LocalPlayerState = LocalController->GetPlayerState<ANF_PlayerState>();
        SetOwnerPlayer(LocalController->GetLocalPlayer());
    }
    else
    {
        SetOwnerPlayer(nullptr);
    }

    UAbilitySystemComponent* TargetASC = nullptr;
    if (IsValid(TargetPlayerState))
    {
        TargetASC = TargetPlayerState->GetAbilitySystemComponent();
    }

    bool bTargetReady = false;
    if (IsValid(TargetASC) && IsValid(TargetPawn))
    {
        bTargetReady = TargetASC->GetAvatarActor() == TargetPawn &&
            TargetASC->HasAttributeSetForAttribute(UNF_PlayerStatusAttribute::GetDownedHealthAttribute()) &&
            TargetASC->HasAttributeSetForAttribute(UNF_PlayerStatusAttribute::GetMaxDownedHealthAttribute());
    }

    const bool bViewerAllowed = bTargetReady && CanLocalPlayerSee(LocalPlayerState, TargetPlayerState);

    if (!bViewerAllowed) ViewModel->SetViewerAllowed(false);

    FNF_ViewModelContext Context;
    Context.Pawn = TargetPawn;
    Context.PlayerState = TargetPlayerState;
    if (bTargetReady) Context.AbilitySystemComponent = TargetASC;

    ViewModel->UpdateViewModelContext(Context);
    ViewModel->SetViewerAllowed(bViewerAllowed);

    UNF_DownedStatusWidget* DownedWidget = Cast<UNF_DownedStatusWidget>(GetUserWidgetObject());
    if (BoundWidget.Get() != DownedWidget)
    {
        if (UNF_DownedStatusWidget* OldWidget = BoundWidget.Get())
        {
            OldWidget->SetDownedViewModel(nullptr);
        }

        BoundWidget = DownedWidget;
        if (IsValid(DownedWidget)) DownedWidget->SetDownedViewModel(ViewModel.Get());
    }
}
