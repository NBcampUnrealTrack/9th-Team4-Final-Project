// NF_HitFeedbackViewModel.cpp
#include "NF_HitFeedbackViewModel.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/Data/NF_PlayerActionDelegateSubsystem.h"

void UNF_HitFeedbackViewModel::OnInitializeViewModel()
{
	RefreshHitSubscription();
}

void UNF_HitFeedbackViewModel::OnViewModelContextChanged()
{
	RefreshHitSubscription();
}

void UNF_HitFeedbackViewModel::OnDeinitializeViewModel()
{
	RemoveHitSubscription();
}

void UNF_HitFeedbackViewModel::RefreshHitSubscription()
{
	APlayerController* PC = GetViewModelContext().PlayerController.Get();
	UNF_PlayerActionDelegateSubsystem* NewSubsystem = nullptr;

	if (IsValid(PC) && PC->IsLocalController())
	{
		if (UWorld* World = PC->GetWorld())
		{
			NewSubsystem = World->GetSubsystem<UNF_PlayerActionDelegateSubsystem>();
		}
	}

	if (NewSubsystem && BoundSubsystem.Get() == NewSubsystem && WeaponHitHandle.IsValid())return;
	

	RemoveHitSubscription();

	if (NewSubsystem)
	{
		BoundSubsystem = NewSubsystem;
		WeaponHitHandle = NewSubsystem->OnWeaponHitConfirmed.AddUObject(this, &ThisClass::HandleWeaponHitConfirmed);
	}
}

void UNF_HitFeedbackViewModel::RemoveHitSubscription()
{
	if (UNF_PlayerActionDelegateSubsystem* Subsystem = BoundSubsystem.Get())
	{
		Subsystem->OnWeaponHitConfirmed.Remove(WeaponHitHandle);
	}

	WeaponHitHandle.Reset();
	BoundSubsystem.Reset();
}

void UNF_HitFeedbackViewModel::HandleWeaponHitConfirmed()
{
	OnHitFeedbackRequested.Broadcast();
}