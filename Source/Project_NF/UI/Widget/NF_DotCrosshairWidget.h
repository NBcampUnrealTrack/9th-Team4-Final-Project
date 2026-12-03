#pragma once

#include "CoreMinimal.h"
#include "UI/Widget/NF_CrosshairWidget.h"
#include "NF_DotCrosshairWidget.generated.h"

UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_DotCrosshairWidget : public UNF_CrosshairWidget
{
	GENERATED_BODY()
	
protected:
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Crosshair")
	TObjectPtr<UWidget> CenterDot;
};
