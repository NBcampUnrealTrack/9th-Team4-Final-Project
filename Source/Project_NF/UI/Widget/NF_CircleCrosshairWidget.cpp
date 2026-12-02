#include "UI/Widget/NF_CircleCrosshairWidget.h"

#include "Components/CanvasPanelSlot.h"
#include "Components/Widget.h"

void UNF_CircleCrosshairWidget::UpdateCrosshairLayout()
{
	if (IsValid(OuterRing) == false)
	{
		return;
	}

	UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(OuterRing->Slot);

	if (IsValid(CanvasSlot) == false)
	{
		return;
	}

	// 부모의 기본 간격과 벌어짐 범위를 원의 반지름으로 사용한다.
	const float RingRadius =
		FMath::Max(0.f, CenterGap)
		+ FMath::Max(0.f, MaxRadius)
		* FMath::Clamp(Radius, 0.f, 1.f);

	const float Diameter = RingRadius * 2.f;
	CanvasSlot->SetAutoSize(false);
	CanvasSlot->SetSize(FVector2D(Diameter, Diameter));
}
