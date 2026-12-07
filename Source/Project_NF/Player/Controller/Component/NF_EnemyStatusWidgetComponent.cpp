#include "NF_EnemyStatusWidgetComponent.h"

#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Player/Data/DataAsset/NF_EnemyStatusDisplayDataAsset.h"
#include "UI/ViewModel/Status/NF_EnemyStatusViewModel.h"
#include "UI/Widget/Status/NF_EnemyStatusWidget.h"

UNF_EnemyStatusWidgetComponent::UNF_EnemyStatusWidgetComponent()
{
	SetIsReplicatedByDefault(false);
	SetWidgetSpace(EWidgetSpace::Screen);
	SetDrawAtDesiredSize(false);
	SetDrawSize(FVector2D(140.0f, 18.0f));
	SetPivot(FVector2D(0.5f, 1.0f));
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetVisibility(false);
}

void UNF_EnemyStatusWidgetComponent::OnRegister()
{
	Super::OnRegister();
	ApplyDataAssetSettings();
}

void UNF_EnemyStatusWidgetComponent::ApplyDataAssetSettings()
{
	if (!IsValid(DisplayDataAsset))return;

	SetDrawAtDesiredSize(DisplayDataAsset->bDrawAtDesiredSize);
	SetDrawSize(FVector2D(
		FMath::Max(1.0, DisplayDataAsset->WidgetSize.X),
		FMath::Max(1.0, DisplayDataAsset->WidgetSize.Y)));
}

bool UNF_EnemyStatusWidgetComponent::EnsureWidgetCreated(APlayerController* ViewingController)
{
	if (GetNetMode() == NM_DedicatedServer){return false;}

	if (!IsValid(ViewingController) || 
		!ViewingController->IsLocalController()|| 
		!IsValid(ViewingController->GetLocalPlayer())) {return false;}

	SetOwnerPlayer(ViewingController->GetLocalPlayer());
	if (IsValid(StatusWidget))
	{
		StatusWidget->SetOwningPlayer(ViewingController);
		return true;
	}

	if (!IsValid(DisplayDataAsset) || !DisplayDataAsset->WidgetClass){return false;}

	StatusWidget = CreateWidget<UNF_EnemyStatusWidget>(ViewingController, DisplayDataAsset->WidgetClass);
	if (!IsValid(StatusWidget)){return false;}

	StatusWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	BoundViewModel.Reset();
	SetWidget(StatusWidget.Get());
	ApplyDataAssetSettings();
	return true;
}

void UNF_EnemyStatusWidgetComponent::ShowStatus(APlayerController* ViewingController,UNF_EnemyStatusViewModel* InViewModel)
{
	if (!IsValid(InViewModel) || !EnsureWidgetCreated(ViewingController))return;

	if (BoundViewModel.Get() != InViewModel)
	{
		StatusWidget->AssignViewModel(InViewModel);
		BoundViewModel = InViewModel;
	}

	ViewingPlayer = ViewingController;
	InViewModel->SetDisplayAllowed(true);
	SetVisibleWithFade(true);
}

void UNF_EnemyStatusWidgetComponent::HideStatus(APlayerController* ViewingController)
{
	if (!IsValid(ViewingController) || ViewingPlayer.Get() != ViewingController)return;

	// 사라지는 동안 마지막 체력 값을 유지하고, 다 사라진 뒤 ViewModel 연결을 해제한다.
	SetVisibleWithFade(false);
	ViewingPlayer.Reset();
}

void UNF_EnemyStatusWidgetComponent::OnFadeOutFinished()
{
	if (UNF_EnemyStatusViewModel* ViewModel = BoundViewModel.Get())
	{
		ViewModel->SetDisplayAllowed(false);
	}
	if (IsValid(StatusWidget))
	{
		StatusWidget->AssignViewModel(nullptr);
	}
	BoundViewModel.Reset();
}

void UNF_EnemyStatusWidgetComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetVisibleImmediate(false);
	SetWidget(nullptr);
	StatusWidget = nullptr;
	BoundViewModel.Reset();
	ViewingPlayer.Reset();
	Super::EndPlay(EndPlayReason);
}
