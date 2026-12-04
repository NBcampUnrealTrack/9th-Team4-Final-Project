#include "UI/Widget/NF_ConsumableSlotWidget.h"

#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FName ConsumableCooldownPercentParamName(TEXT("Percent"));
}

void UNF_ConsumableSlotWidget::SetCooldownPercent(float InPercent)
{
	if (!IsValid(IMG_Cooldown)) return;

	if (UMaterialInstanceDynamic* Material = IMG_Cooldown->GetDynamicMaterial())
	{
		Material->SetScalarParameterValue(ConsumableCooldownPercentParamName, FMath::Clamp(InPercent, 0.0f, 1.0f));
	}
}
