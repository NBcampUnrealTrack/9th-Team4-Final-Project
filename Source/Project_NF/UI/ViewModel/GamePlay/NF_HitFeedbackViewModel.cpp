// NF_HitFeedbackViewModel.cpp
#include "NF_HitFeedbackViewModel.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/Data/NF_PlayerActionDelegateSubsystem.h"

void UNF_HitFeedbackViewModel::OnInitializeViewModel()
{
	RefreshHitSubscription();
	RefreshDamageSubscription();
}

void UNF_HitFeedbackViewModel::OnViewModelContextChanged()
{
	RefreshHitSubscription();
	RefreshDamageSubscription();
}

void UNF_HitFeedbackViewModel::OnDeinitializeViewModel()
{
	RemoveHitSubscription();
	RemoveDamageSubscription();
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

void UNF_HitFeedbackViewModel::RefreshDamageSubscription()
{
	RemoveDamageSubscription();

	APlayerController* PC = GetViewModelContext().PlayerController.Get();

	if (IsValid(PC) == false || PC->IsLocalController() == false) return;

	UWorld* World = PC->GetWorld();
	if (IsValid(World) == false)return;

	auto* Subsystem =World->GetSubsystem<UNF_PlayerActionDelegateSubsystem>();

	if (IsValid(Subsystem) == false)return;

	DamageSubsystem = Subsystem;
	//DamageReceivedHandle = Subsystem->OnDamageReceived.AddUObject(this,&ThisClass::HandleDamageReceived);
}

void UNF_HitFeedbackViewModel::RemoveDamageSubscription()
{
	if (auto* Subsystem = DamageSubsystem.Get())
	{
		//Subsystem->OnDamageReceived.Remove(DamageReceivedHandle);
	}

	DamageReceivedHandle.Reset();
	DamageSubsystem.Reset();
}

void UNF_HitFeedbackViewModel::HandleDamageReceived(APlayerController* DamagedController)
{
	if (DamagedController != GetViewModelContext().PlayerController.Get())return;

	OnDamageFeedbackRequested.Broadcast();
}
