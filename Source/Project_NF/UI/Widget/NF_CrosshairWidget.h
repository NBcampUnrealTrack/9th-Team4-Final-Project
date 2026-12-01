#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_CrosshairWidget.generated.h"

UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_CrosshairWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Crosshair")
	void SetMaxRadius(float InValue);

	UFUNCTION(BlueprintCallable, Category="Crosshair")
	void UpdateRadius(float InValue);

	UFUNCTION(BlueprintCallable, Category="Crosshair")
	void NotifyShotFired();

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crosshair", meta=(ClampMin="0.0", UIMin="0.0"))
	float CenterGap = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crosshair", meta=(ClampMin="0.0", UIMin="0.0"))
	float MaxRadius = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crosshair", meta=(ClampMin="0.0", ClampMax="1.0", UIMin="0.0", UIMax="1.0"))
	float Radius = 0.f;

	// 자식 위젯에서 벌어짐 값을 각 크로스헤어 형태에 적용
	virtual void UpdateCrosshairLayout();
};
