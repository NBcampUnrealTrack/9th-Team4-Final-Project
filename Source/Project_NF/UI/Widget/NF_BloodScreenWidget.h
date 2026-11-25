#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_BloodScreenWidget.generated.h"

class UNF_HitFeedbackViewModel;

UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_BloodScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetHitFeedbackViewModel(UNF_HitFeedbackViewModel* NewViewModel);

protected:
	virtual void NativeDestruct() override;

	UFUNCTION(BlueprintImplementableEvent, Category = "NF|UI|BloodScreen")
	void PlayBloodScreen();

private:
	void HandleDamageFeedbackRequested();

	TWeakObjectPtr<UNF_HitFeedbackViewModel> BoundViewModel;
	FDelegateHandle DamageFeedbackHandle;
};