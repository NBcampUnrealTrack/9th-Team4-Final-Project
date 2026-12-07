// NF_HitMarkerWidget.cpp
#include "NF_HitMarkerWidget.h"
#include "UI/ViewModel/GamePlay/NF_HitFeedbackViewModel.h"

void UNF_HitMarkerWidget::SetHitFeedbackViewModel(
	UNF_HitFeedbackViewModel* NewViewModel)
{
	if (NewViewModel && BoundHitFeedbackVM.Get() == NewViewModel &&HitFeedbackHandle.IsValid())return;

	if (UNF_HitFeedbackViewModel* OldViewModel = BoundHitFeedbackVM.Get())
	{
		OldViewModel->OnHitFeedbackRequested.Remove(HitFeedbackHandle);
	}

	HitFeedbackHandle.Reset();
	BoundHitFeedbackVM.Reset();

	if (IsValid(NewViewModel))
	{
		BoundHitFeedbackVM = NewViewModel;
		HitFeedbackHandle = NewViewModel->OnHitFeedbackRequested.AddUObject(this, &ThisClass::NotifyHitConfirmed);
	}
}

void UNF_HitMarkerWidget::NativeDestruct()
{
	SetHitFeedbackViewModel(nullptr);
	Super::NativeDestruct();
}