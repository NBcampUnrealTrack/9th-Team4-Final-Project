#pragma once

#include "CoreMinimal.h"
#include "UI/Widget/NF_CrosshairWidget.h"
#include "NF_CircleCrosshairWidget.generated.h"

UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_CircleCrosshairWidget : public UNF_CrosshairWidget
{
	GENERATED_BODY()

protected:
	virtual void UpdateCrosshairLayout() override;
	
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Crosshair")
	TObjectPtr<UWidget> OuterRing;
};
