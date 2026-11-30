#include "UI/Widget/NF_CrosshairPanelWidget.h"

#include "Components/SizeBox.h"
#include "GameFramework/PlayerController.h"
#include "UI/ViewModel/GamePlay/NF_CrosshairViewModel.h"
#include "UI/Widget/NF_CrosshairWidget.h"

void UNF_CrosshairPanelWidget::SetCrosshairClass(TSubclassOf<UUserWidget> InClass)
{
	if (!IsValid(CrosshairSlot.Get()))return;

	if (InClass == nullptr && IsValid(CrosshairViewModel.Get()))
	{
		InClass = DefaultCrosshairClass;
	}
	
	if (IsValid(ActiveCrosshairWidget.Get()) &&ActiveCrosshairWidget->GetClass() == InClass.Get()) return;

	if (IsValid(ActiveCrosshairWidget.Get()))
	{
		ActiveCrosshairWidget->RemoveFromParent();
	}
	ActiveCrosshairWidget = nullptr;

	if (InClass == nullptr)return;

	APlayerController* Controller = GetOwningPlayer();
	if (!IsValid(Controller) || !Controller->IsLocalController())return;

	UUserWidget* NewWidget = CreateWidget<UUserWidget>(Controller, InClass);
	if (!IsValid(NewWidget))return;
	
	CrosshairSlot->SetContent(NewWidget);
	NewWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	ActiveCrosshairWidget = NewWidget;
	
	ApplyCurrentSpread();
}

void UNF_CrosshairPanelWidget::SetCrosshairViewModel(UNF_CrosshairViewModel* NewViewModel)
{
	if (CrosshairViewModel.Get() == NewViewModel)
	{
		ApplyCurrentSpread();
		return;
	}

	if (IsValid(CrosshairViewModel.Get()) && SpreadChangedHandle.IsValid())
	{
		CrosshairViewModel->RemoveFieldValueChangedDelegate(SpreadFieldId, SpreadChangedHandle);
	}

	SpreadChangedHandle.Reset();
	SpreadFieldId = UE::FieldNotification::FFieldId();
	CrosshairViewModel = NewViewModel;

	if (!IsValid(NewViewModel))
	{
		SetCrosshairClass(TSubclassOf<UUserWidget>());
		return;
	}

	const auto& Descriptor = NewViewModel->GetFieldNotificationDescriptor();
	SpreadFieldId = Descriptor.GetField(NewViewModel->GetClass(), TEXT("SpreadFraction"));
	
	if (SpreadFieldId.IsValid())
	{
		SpreadChangedHandle = NewViewModel->AddFieldValueChangedDelegate(
			SpreadFieldId,INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleSpreadChanged));
	}

	SetCrosshairClass(NewViewModel->GetActiveCrosshairClass());
	ApplyCurrentSpread();
}

void UNF_CrosshairPanelWidget::ApplyCurrentSpread()
{
	auto* Crosshair = Cast<UNF_CrosshairWidget>(ActiveCrosshairWidget.Get());
	if (!IsValid(Crosshair) || !IsValid(CrosshairViewModel.Get())) return;

	Crosshair->UpdateRadius(CrosshairViewModel->GetSpreadFraction());
}

void UNF_CrosshairPanelWidget::HandleSpreadChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
	if (Object == CrosshairViewModel.Get())
	{
		ApplyCurrentSpread();
	}
}

void UNF_CrosshairPanelWidget::NativeDestruct()
{
	SetCrosshairViewModel(nullptr);
	SetCrosshairClass(TSubclassOf<UUserWidget>());
	Super::NativeDestruct();
}
