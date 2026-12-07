#pragma once

#include "CoreMinimal.h"
#include "Enemy/Monster/Component/NF_FadeWidgetComponent.h"
#include "NF_InteractionPopUpComponent.generated.h"

class APlayerController;
class UUserWidget;
class UNF_InteractionPopUpDataAsset;

UCLASS(ClassGroup = (UI),meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_InteractionPopUpComponent : public UNF_FadeWidgetComponent
{
	GENERATED_BODY()

public:
	UNF_InteractionPopUpComponent();

	void ShowPopUp(APlayerController* ViewingController);
	void HidePopUp(APlayerController* ViewingController);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnVisibilityChanged() override;

private:
	bool EnsurePopUpCreated(APlayerController* ViewingController);

private:

	UPROPERTY(EditAnywhere, Category = "NF|InteractionPopUp")
	TObjectPtr<UNF_InteractionPopUpDataAsset> PopUpDataAsset;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> PopUpWidget;

	TWeakObjectPtr<APlayerController> ViewingPlayer;

	// ShowPopUp으로 요청된 표시 상태. 부모 메시의 SetVisibility 전파로 켜지는 것과 구분한다.
	bool bPopUpRequested = false;
};
