#pragma once

#include "CoreMinimal.h"
#include "UI/Widget/NF_CrosshairWidget.h"
#include "NF_CrossCrosshairWidget.generated.h"

UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_CrossCrosshairWidget : public UNF_CrosshairWidget
{
	GENERATED_BODY()

protected:
	virtual void UpdateCrosshairLayout() override;

	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Crosshair")
	TObjectPtr<UWidget> CrosshairTop;

	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Crosshair")
	TObjectPtr<UWidget> CrosshairBottom;

	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Crosshair")
	TObjectPtr<UWidget> CrosshairLeft;

	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Crosshair")
	TObjectPtr<UWidget> CrosshairRight;
};
