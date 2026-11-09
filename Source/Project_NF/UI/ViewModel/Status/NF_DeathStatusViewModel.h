#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_DeathStatusViewModel.generated.h"

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_DeathStatusViewModel : public UNF_ViewModelBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, FieldNotify, Category = "NF|UI|Death")
	ESlateVisibility GetDeathPanelVisibility() const;

protected:
	virtual void OnInitializeViewModel() override;
	virtual void OnViewModelContextChanged() override;
	virtual void OnDeinitializeViewModel() override;

private:
	void StartRefreshTimer();
	void StopRefreshTimer();
	void RefreshViewModel();
	void ApplyDisplay(bool bNewShowDeathPanel, const FText& NewDetailText);

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Death", meta = (AllowPrivateAccess = "true"))
	bool bShowDeathPanel = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Death", meta = (AllowPrivateAccess = "true"))
	FText DeathDetailText;

	TWeakObjectPtr<UWorld> RefreshTimerWorld;
	FTimerHandle RefreshTimerHandle;
};
