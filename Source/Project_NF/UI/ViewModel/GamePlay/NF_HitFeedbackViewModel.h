// NF_HitFeedbackViewModel.h
#pragma once

#include "CoreMinimal.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_HitFeedbackViewModel.generated.h"

class UNF_PlayerActionDelegateSubsystem;
class APlayerController;

DECLARE_MULTICAST_DELEGATE(FNF_OnDamageFeedbackRequested);
DECLARE_MULTICAST_DELEGATE(FNF_OnHitFeedbackRequested);

UCLASS()
class PROJECT_NF_API UNF_HitFeedbackViewModel : public UNF_ViewModelBase
{
	GENERATED_BODY()
	
protected:
	virtual void OnInitializeViewModel() override;
	virtual void OnViewModelContextChanged() override;
	virtual void OnDeinitializeViewModel() override;
	
#pragma region HitMarker
public:
	FNF_OnHitFeedbackRequested OnHitFeedbackRequested;
	
private:
	void RefreshHitSubscription();
	void RemoveHitSubscription();
	void HandleWeaponHitConfirmed();

	TWeakObjectPtr<UNF_PlayerActionDelegateSubsystem> BoundSubsystem;
	FDelegateHandle WeaponHitHandle;
#pragma endregion
	
#pragma region BloodScreen
public:
	FNF_OnDamageFeedbackRequested OnDamageFeedbackRequested;
	
private:
	void RefreshDamageSubscription();
	void RemoveDamageSubscription();
	void HandleDamageReceived(APlayerController* DamagedController);

	TWeakObjectPtr<UNF_PlayerActionDelegateSubsystem> DamageSubsystem;
	FDelegateHandle DamageReceivedHandle;
#pragma endregion
};