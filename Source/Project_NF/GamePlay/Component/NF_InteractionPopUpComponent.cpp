#include "GamePlay/Component/NF_InteractionPopUpComponent.h"

#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "Data/DataAsset/NF_InteractionPopUpDataAsset.h"

UNF_InteractionPopUpComponent::UNF_InteractionPopUpComponent()
{
    SetIsReplicatedByDefault(false);

    SetWidgetSpace(EWidgetSpace::Screen);
    SetDrawAtDesiredSize(false);
    SetDrawSize(FVector2D(48.0f, 48.0f));
    SetPivot(FVector2D(0.5f, 0.5f));

    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
    SetVisibility(false);
}

bool UNF_InteractionPopUpComponent::EnsurePopUpCreated(APlayerController* ViewingController)
{
    if (!IsValid(ViewingController)) {return false;}

    if (GetNetMode() == NM_DedicatedServer) {return false;}

    if (!ViewingController->IsLocalController()) {return false;}

    if (!IsValid(ViewingController->GetLocalPlayer())) {return false;}

    SetOwnerPlayer(ViewingController->GetLocalPlayer());

    if (IsValid(PopUpWidget))
    {
        PopUpWidget->SetOwningPlayer(ViewingController);
        return true;
    }

    if (!IsValid(PopUpDataAsset)) {return false;}

    if (!PopUpDataAsset->PopUpWidgetClass) {return false;}

    PopUpWidget = CreateWidget<UUserWidget>(ViewingController,PopUpDataAsset->PopUpWidgetClass);

    if (!IsValid(PopUpWidget)){return false;}

    PopUpWidget->SetVisibility(ESlateVisibility::HitTestInvisible);

    SetWidget(PopUpWidget.Get());

    SetDrawSize(FVector2D(FMath::Max(1.0, PopUpDataAsset->DrawSize.X),FMath::Max(1.0, PopUpDataAsset->DrawSize.Y)));

    SetDrawAtDesiredSize(PopUpDataAsset->bDrawAtDesiredSize);

    return true;
}

void UNF_InteractionPopUpComponent::ShowPopUp(APlayerController* ViewingController)
{
    if (!EnsurePopUpCreated(ViewingController)) return;

    ViewingPlayer = ViewingController;

    SetVisibility(true);
}

void UNF_InteractionPopUpComponent::HidePopUp(APlayerController* ViewingController)
{
    if (!IsValid(ViewingController)) return;

    if (ViewingPlayer.Get() != ViewingController) return;

    SetVisibility(false);

    ViewingPlayer.Reset();
}

void UNF_InteractionPopUpComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    SetVisibility(false);
    SetWidget(nullptr);

    PopUpWidget = nullptr;
    ViewingPlayer.Reset();

    Super::EndPlay(EndPlayReason);
}
