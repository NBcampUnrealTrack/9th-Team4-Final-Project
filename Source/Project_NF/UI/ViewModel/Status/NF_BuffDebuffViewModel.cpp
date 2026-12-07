#include "UI/ViewModel/Status/NF_BuffDebuffViewModel.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "Common/Component/NF_BuffStatusComponent.h"

namespace
{
	// 컴포넌트는 HUD 생성보다 늦게 복제될 수 있다.
	constexpr float FindComponentRetryInterval = 0.5f;
}

void UNF_BuffDebuffViewModel::OnInitializeViewModel()
{
	Super::OnInitializeViewModel();
	RebindStatusComponent();
}

void UNF_BuffDebuffViewModel::OnViewModelContextChanged()
{
	Super::OnViewModelContextChanged();
	RebindStatusComponent();
}

void UNF_BuffDebuffViewModel::OnDeinitializeViewModel()
{
	ClearFindTimer();
	UnbindStatusComponent();
	SetStatuses(TArray<FNF_BuffStatusEntry>());
	Super::OnDeinitializeViewModel();
}

void UNF_BuffDebuffViewModel::RebindStatusComponent()
{
	APawn* Pawn = GetViewModelContext().Pawn.Get();
	UNF_BuffStatusComponent* NewComponent = UNF_BuffStatusComponent::FindBuffStatusComponent(Pawn);

	if (NewComponent != StatusComponent.Get())
	{
		UnbindStatusComponent();
		StatusComponent = NewComponent;
		if (IsValid(NewComponent))
		{
			NewComponent->OnBuffStatusesChanged.AddUniqueDynamic(this, &ThisClass::HandleBuffStatusesChanged);
		}
	}

	ClearFindTimer();
	if (!IsValid(NewComponent) && IsValid(Pawn))
	{
		if (UWorld* World = Pawn->GetWorld())
		{
			TimerWorld = World;
			World->GetTimerManager().SetTimer(FindComponentTimer,
				FTimerDelegate::CreateUObject(this, &ThisClass::RebindStatusComponent), FindComponentRetryInterval, false);
		}
	}

	RefreshStatuses();
}

void UNF_BuffDebuffViewModel::UnbindStatusComponent()
{
	if (UNF_BuffStatusComponent* Component = StatusComponent.Get())
	{
		Component->OnBuffStatusesChanged.RemoveDynamic(this, &ThisClass::HandleBuffStatusesChanged);
	}
	StatusComponent.Reset();
}

void UNF_BuffDebuffViewModel::ClearFindTimer()
{
	if (UWorld* World = TimerWorld.Get())
	{
		World->GetTimerManager().ClearTimer(FindComponentTimer);
	}
	FindComponentTimer.Invalidate();
	TimerWorld.Reset();
}

void UNF_BuffDebuffViewModel::HandleBuffStatusesChanged()
{
	RefreshStatuses();
}

void UNF_BuffDebuffViewModel::RefreshStatuses()
{
	const UNF_BuffStatusComponent* Component = StatusComponent.Get();
	SetStatuses(IsValid(Component) ? Component->GetBuffStatuses() : TArray<FNF_BuffStatusEntry>());
}

void UNF_BuffDebuffViewModel::SetStatuses(const TArray<FNF_BuffStatusEntry>& NewStatuses)
{
	UE_MVVM_SET_PROPERTY_VALUE(Statuses, NewStatuses);
}

float UNF_BuffDebuffViewModel::GetRemainingTime(const FNF_BuffStatusEntry& Status) const
{
	const UNF_BuffStatusComponent* Component = StatusComponent.Get();
	return IsValid(Component) ? Component->GetRemainingTime(Status) : 0.f;
}
