#include "UI/Widget/NF_CrosshairWidget.h"

#include "Components/Widget.h"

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
	const float Distance = FMath::Max(0.f, CenterGap)
		+ FMath::Max(0.f, MaxRadius) * FMath::Clamp(Radius, 0.f, 1.f);
	
	if (CrosshairTop)
	{
		CrosshairTop->SetRenderTranslation(FVector2D(0.f, -Distance));
	}
	if (CrosshairBottom)
	{
		CrosshairBottom->SetRenderTranslation(FVector2D(0.f, Distance));
	}
	if (CrosshairLeft)
	{
		CrosshairLeft->SetRenderTranslation(FVector2D(-Distance, 0.f));
	}
	if (CrosshairRight)
	{
		CrosshairRight->SetRenderTranslation(FVector2D(Distance, 0.f));
	}
}
