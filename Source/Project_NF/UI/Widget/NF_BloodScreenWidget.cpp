#include "NF_BloodScreenWidget.h"

#include "UI/ViewModel/GamePlay/NF_HitFeedbackViewModel.h"

void UNF_BloodScreenWidget::SetHitFeedbackViewModel(UNF_HitFeedbackViewModel* NewViewModel)
{
	if (auto* OldViewModel = BoundViewModel.Get())
	{
		OldViewModel->OnDamageFeedbackRequested.Remove(DamageFeedbackHandle);
	}

	DamageFeedbackHandle.Reset();
	BoundViewModel.Reset();

	if (!IsValid(NewViewModel)) return;
	
	BoundViewModel = NewViewModel;
	DamageFeedbackHandle =
		NewViewModel->OnDamageFeedbackRequested.AddUObject(this,&ThisClass::HandleDamageFeedbackRequested);
}

void UNF_BloodScreenWidget::HandleDamageFeedbackRequested()
{
	PlayBloodScreen();
}

void UNF_BloodScreenWidget::NativeDestruct()
{
	SetHitFeedbackViewModel(nullptr);
	Super::NativeDestruct();
}