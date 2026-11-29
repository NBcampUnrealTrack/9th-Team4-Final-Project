#include "Player/Component/NF_TeamSignWidgetComponent.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Player/Data/NF_TeamSignDataAsset.h"
#include "Player/State/NF_PlayerState.h"
#include "UI/ViewModel/Status/NF_TeamDiamondViewModel.h"
#include "UI/Widget/Status/NF_TeamSignWidget.h"

UNF_TeamSignWidgetComponent::UNF_TeamSignWidgetComponent()
{
    SetIsReplicatedByDefault(false);
    SetWidgetSpace(EWidgetSpace::Screen);
    SetDrawSize(FVector2D(24.0f, 24.0f));
    SetPivot(FVector2D(0.5f, 0.5f));
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
}

void UNF_TeamSignWidgetComponent::BeginPlay()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        SetWidgetClass(nullptr);
        SetVisibility(false);
        Super::BeginPlay();
        SetComponentTickEnabled(false);
        return;
    }
    
    ApplyDataAssetSettings();
    Super::BeginPlay();

    if (!GetWidgetClass() ||!GetWidgetClass()->IsChildOf(UNF_TeamSignWidget::StaticClass())) return;
    

    ViewModel = NewObject<UNF_TeamDiamondViewModel>(this);
    InitWidget();
    RefreshPresentation();

    GetWorld()->GetTimerManager().SetTimer(
        RefreshTimerHandle,
        this,
        &ThisClass::RefreshPresentation,
        0.2f,
        true);
}

void UNF_TeamSignWidgetComponent::RefreshPresentation()
{
    if (!IsValid(ViewModel)) return;

    const APawn* TargetPawn = Cast<APawn>(GetOwner());
    ANF_PlayerState* TargetState = nullptr;

    if (IsValid(TargetPawn))
    {
        TargetState = TargetPawn->GetPlayerState<ANF_PlayerState>();
    }

    ViewModel->SetTargetPlayerState(TargetState);

    UNF_TeamSignWidget* CurrentWidget =Cast<UNF_TeamSignWidget>(GetUserWidgetObject());

    if (BoundWidget.Get() == CurrentWidget) return;

    if (UNF_TeamSignWidget* PreviousWidget = BoundWidget.Get())
    {
        PreviousWidget->SetTeamDiamondViewModel(nullptr);
    }

    BoundWidget = CurrentWidget;

    if (IsValid(CurrentWidget))
    {
        CurrentWidget->SetTeamDiamondViewModel(ViewModel.Get());
    }
}

void UNF_TeamSignWidgetComponent::ApplyDataAssetSettings()
{
    if (GetNetMode() == NM_DedicatedServer) return;
    if (!IsValid(TeamSignDataAsset)) return;

    SetWidgetClass(TeamSignDataAsset->WidgetClass);
    SetDrawAtDesiredSize(TeamSignDataAsset->bDrawAtDesiredSize);

    const FVector2D& Size = TeamSignDataAsset->DrawSize;
    SetDrawSize(FVector2D(FMath::Max(1.0f, Size.X),FMath::Max(1.0f, Size.Y)));

}

void UNF_TeamSignWidgetComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(RefreshTimerHandle);
    }

    if (UNF_TeamSignWidget* SignWidget = BoundWidget.Get())
    {
        SignWidget->SetTeamDiamondViewModel(nullptr);
    }

    if (IsValid(ViewModel))
    {
        ViewModel->SetTargetPlayerState(nullptr);
    }

    BoundWidget.Reset();
    ViewModel = nullptr;

    Super::EndPlay(EndPlayReason);
}

void UNF_TeamSignWidgetComponent::OnRegister()
{
    ApplyDataAssetSettings();
    Super::OnRegister();
}
