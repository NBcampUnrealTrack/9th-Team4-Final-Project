#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_HitMarkerWidget.generated.h"

class UNF_HitFeedbackViewModel;

UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_HitMarkerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, BlueprintImplementableEvent, Category = "NF|UI|HitMarker")
	void NotifyHitConfirmed();

	void SetHitFeedbackViewModel(UNF_HitFeedbackViewModel* NewViewModel);

protected:
	virtual void NativeDestruct() override;

private:
	TWeakObjectPtr<UNF_HitFeedbackViewModel> BoundHitFeedbackVM;
	FDelegateHandle HitFeedbackHandle;
};
