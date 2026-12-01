#include "UI/Widget/NF_CrosshairWidget.h"

void UNF_CrosshairWidget::SetMaxRadius(float InValue)
{
	MaxRadius = FMath::Max(0.f, InValue);
	UpdateCrosshairLayout();
}

void UNF_CrosshairWidget::UpdateRadius(float InValue)
{
	Radius = FMath::Clamp(InValue, 0.f, 1.f);
	UpdateCrosshairLayout();
}

void UNF_CrosshairWidget::NotifyShotFired()
{
}

void UNF_CrosshairWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	UpdateCrosshairLayout();
}

void UNF_CrosshairWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	UpdateCrosshairLayout();
}

void UNF_CrosshairWidget::UpdateCrosshairLayout()
{
}
