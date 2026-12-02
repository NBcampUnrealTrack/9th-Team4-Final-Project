#include "UI/Widget/NF_CrosshairPanelWidget.h"

#include "Components/SizeBox.h"
#include "GameFramework/PlayerController.h"
#include "UI/ViewModel/GamePlay/NF_CrosshairViewModel.h"
#include "UI/Widget/NF_CrosshairWidget.h"
#include "Core/Crosshair/NF_CrosshairSettingsSubsystem.h"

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

void UNF_CrosshairPanelWidget::ApplySavedCrosshairPreset()
{
	if (const UNF_CrosshairSettingsSubsystem* Settings = UNF_CrosshairSettingsSubsystem::Get(GetOwningLocalPlayer()))
	{
		// 못 불러오면 nullptr이고, 그러면 WBP에 지정된 기본값을 그대로 쓴다.
		SetDefaultCrosshairClass(Settings->GetSelectedCrosshairClass());
	}
}

void UNF_CrosshairPanelWidget::SetDefaultCrosshairClass(TSubclassOf<UUserWidget> NewClass)
{
	if (!NewClass || DefaultCrosshairClass == NewClass) return;
	const bool bShowingDefault = IsValid(ActiveCrosshairWidget.Get()) && ActiveCrosshairWidget->GetClass() == DefaultCrosshairClass.Get();
	DefaultCrosshairClass = NewClass;
	if (bShowingDefault)
	{
		SetCrosshairClass(nullptr); // 뷰모델이 있으면 DefaultCrosshairClass로 대체됨
	}
}

void UNF_CrosshairPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	
	if (UNF_CrosshairSettingsSubsystem* Settings = UNF_CrosshairSettingsSubsystem::Get(GetOwningLocalPlayer()))
	{
		CrosshairPresetChangedHandle = Settings->OnCrosshairPresetChanged.AddUObject(this, &ThisClass::ApplySavedCrosshairPreset);
	}
	
	ApplySavedCrosshairPreset();
}

void UNF_CrosshairPanelWidget::NativeDestruct()
{
	if (UNF_CrosshairSettingsSubsystem* Settings = UNF_CrosshairSettingsSubsystem::Get(GetOwningLocalPlayer()))
	{
		Settings->OnCrosshairPresetChanged.Remove(CrosshairPresetChangedHandle);
	}
	CrosshairPresetChangedHandle.Reset();
	
	SetCrosshairViewModel(nullptr);
	SetCrosshairClass(TSubclassOf<UUserWidget>());
	Super::NativeDestruct();
}
