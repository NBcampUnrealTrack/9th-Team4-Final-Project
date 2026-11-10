#pragma once

#include "CoreMinimal.h"
#include "Components/WidgetComponent.h"
#include "NF_InteractionPopUpComponent.generated.h"

class APlayerController;
class UUserWidget;
class UNF_InteractionPopUpDataAsset;

UCLASS(ClassGroup = (UI),meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_InteractionPopUpComponent : public UWidgetComponent
{
	GENERATED_BODY()

public:
	UNF_InteractionPopUpComponent();

	void ShowPopUp(APlayerController* ViewingController);
	void HidePopUp(APlayerController* ViewingController);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool EnsurePopUpCreated(APlayerController* ViewingController);

private:

	UPROPERTY(EditAnywhere, Category = "NF|InteractionPopUp")
	TObjectPtr<UNF_InteractionPopUpDataAsset> PopUpDataAsset;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> PopUpWidget;

	TWeakObjectPtr<APlayerController> ViewingPlayer;
};
