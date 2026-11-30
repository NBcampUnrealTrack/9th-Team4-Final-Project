#include "Player/Component/NF_TeamSignWidgetComponent.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GAS/Tags/NFTag_Player.h"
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

    if (!IsValid(TeamSignDataAsset)) return;
    if (!GetWidgetClass() ||!GetWidgetClass()->IsChildOf(UNF_TeamSignWidget::StaticClass())) return;
    
    ViewModel = NewObject<UNF_TeamDiamondViewModel>(this);
    InitWidget();
    RefreshPresentation();

    const float Interval = FMath::Max(0.02f, TeamSignDataAsset->VisibilityRefreshIntervalSeconds);

    GetWorld()->GetTimerManager().SetTimer(
        RefreshTimerHandle,
        this,
        &ThisClass::RefreshPresentation,
        Interval,
        true);
}

void UNF_TeamSignWidgetComponent::RefreshPresentation()
{
    const APawn* TargetPawn = Cast<APawn>(GetOwner());
    ANF_PlayerState* TargetState = nullptr;

    if (IsValid(TargetPawn))
    {
        TargetState = TargetPawn->GetPlayerState<ANF_PlayerState>();
    }

    if (!IsValid(ViewModel))
    {
        SetVisibility(false);
        return;
    }

    ViewModel->SetTargetPlayerState(TargetState);

    UNF_TeamSignWidget* CurrentWidget =Cast<UNF_TeamSignWidget>(GetUserWidgetObject());

    if (BoundWidget.Get() != CurrentWidget)
    {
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

    // 위젯 인스턴스가 같아도 거리와 시야는 매번 다시 판정한다.
    const bool bShouldShow =IsValid(CurrentWidget) && ShouldShowTeamSign(TargetPawn, TargetState);

    if (IsVisible() != bShouldShow)
    {
        SetVisibility(bShouldShow);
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

bool UNF_TeamSignWidgetComponent::ShouldShowTeamSign(const APawn* TargetPawn,const ANF_PlayerState* TargetState) const
{
    UWorld* World = GetWorld();
    if (!World || !IsValid(TeamSignDataAsset)) { return false;}
    if (!IsValid(TargetPawn) || !IsValid(TargetState)) { return false;}

    // 클라이언트당 로컬 플레이어 1명인 현재 멀티플레이 구조 기준.
    APlayerController* Viewer = World->GetFirstPlayerController();
    if (!IsValid(Viewer) || !Viewer->IsLocalController()) { return false;}

    const APawn* ViewerPawn = Viewer->GetPawn();
    if (!IsValid(ViewerPawn) || ViewerPawn == TargetPawn) { return false;}

    const float NormalDistanceCm =
        FMath::Max(0.0f, TeamSignDataAsset->NormalVisibleDistanceMeters) * 100.0f;

    const float DistanceSquared = FVector::DistSquared(
        ViewerPawn->GetActorLocation(),
        TargetPawn->GetActorLocation());

    if (DistanceSquared > FMath::Square(NormalDistanceCm))
    {
        const UAbilitySystemComponent* TargetASC =
            TargetState->GetAbilitySystemComponent();

        if (!IsValid(TargetASC)) { return false;}
        if (!TargetASC->HasMatchingGameplayTag(NFTag_Player::State_CombatRevealed)) { return false;}
    }

    FVector CameraLocation;
    FRotator CameraRotation;
    Viewer->GetPlayerViewPoint(CameraLocation, CameraRotation);

    const FVector SightTarget = TargetPawn->GetPawnViewLocation();

    FCollisionQueryParams QueryParams;
    QueryParams.AddIgnoredActor(ViewerPawn);
    QueryParams.AddIgnoredActor(TargetPawn);

    const bool bIsBlocked = World->LineTraceTestByChannel(
        CameraLocation,SightTarget,ECC_Visibility,QueryParams);

    return !bIsBlocked;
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
