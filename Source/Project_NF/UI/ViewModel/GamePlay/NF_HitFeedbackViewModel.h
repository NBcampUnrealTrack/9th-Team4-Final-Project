// NF_HitFeedbackViewModel.h
#pragma once

#include "CoreMinimal.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_HitFeedbackViewModel.generated.h"

class UNF_PlayerActionDelegateSubsystem;

DECLARE_MULTICAST_DELEGATE(FNF_OnHitFeedbackRequested);

UCLASS()
class PROJECT_NF_API UNF_HitFeedbackViewModel : public UNF_ViewModelBase
{
	GENERATED_BODY()

public:
	FNF_OnHitFeedbackRequested OnHitFeedbackRequested;

protected:
	virtual void OnInitializeViewModel() override;
	virtual void OnViewModelContextChanged() override;
	virtual void OnDeinitializeViewModel() override;

private:
	void RefreshHitSubscription();
	void RemoveHitSubscription();
	void HandleWeaponHitConfirmed();

	TWeakObjectPtr<UNF_PlayerActionDelegateSubsystem> BoundSubsystem;
	FDelegateHandle WeaponHitHandle;
};