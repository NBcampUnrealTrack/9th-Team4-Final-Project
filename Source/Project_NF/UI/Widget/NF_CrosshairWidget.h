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
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Crosshair")
	TObjectPtr<UWidget> CrosshairTop;

	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Crosshair")
	TObjectPtr<UWidget> CrosshairBottom;

	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Crosshair")
	TObjectPtr<UWidget> CrosshairLeft;

	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Crosshair")
	TObjectPtr<UWidget> CrosshairRight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crosshair", meta=(ClampMin="0.0", UIMin="0.0"))
	float CenterGap = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crosshair", meta=(ClampMin="0.0", UIMin="0.0"))
	float MaxRadius = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crosshair", meta=(ClampMin="0.0", ClampMax="1.0", UIMin="0.0", UIMax="1.0"))
	float Radius = 0.f;

	// Cosmetic only: these values never affect projectile spread.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crosshair|Movement", meta=(ClampMin="1.0", Units="cm/s"))
	float MovementReferenceSpeed = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crosshair|Movement", meta=(ClampMin="0.0", ClampMax="1.0"))
	float MaxMovementSpread = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crosshair|Movement", meta=(ClampMin="0.0", ClampMax="1.0"))
	float AirborneSpread = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crosshair|Movement", meta=(ClampMin="0.0", ClampMax="1.0"))
	float TraversalSpread = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crosshair|Movement", meta=(ClampMin="0.0"))
	float MovementSpreadExpandSpeed = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crosshair|Movement", meta=(ClampMin="0.0"))
	float MovementSpreadRecoverySpeed = 8.f;

private:
	void RefreshWeaponSpread(float DeltaTime = 0.f);
	void UpdateCrosshairLayout();
	void UpdateCrosshairVisibility();

	float CurrentMovementSpread = 0.f;
};
