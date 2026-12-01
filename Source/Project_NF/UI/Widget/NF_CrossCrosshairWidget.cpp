#include "UI/Widget/NF_CrossCrosshairWidget.h"

#include "Components/Widget.h"

void UNF_CrossCrosshairWidget::UpdateCrosshairLayout()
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
