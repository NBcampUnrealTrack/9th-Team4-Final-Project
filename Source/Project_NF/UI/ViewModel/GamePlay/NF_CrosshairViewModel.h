#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "UI/ViewModel/Base/NF_GASViewModelBase.h"
#include "NF_CrosshairViewModel.generated.h"

class UNF_UIManagerSubsystem;
class ANF_WeaponBase;
class UNF_WeaponComponent;
class UUserWidget;
class APlayerController;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_CrosshairViewModel : public UNF_GASViewModelBase
{
	GENERATED_BODY()

public:
	TSubclassOf<UUserWidget> GetActiveCrosshairClass() const {return ActiveCrosshairClass;}
	void UpdatePresentation(float DeltaTime);
	float GetSpreadFraction() const { return SpreadFraction; }

protected:
	virtual void OnInitializeViewModel() override;
	virtual void OnViewModelContextChanged() override;
	virtual void OnDeinitializeViewModel() override;
	
	virtual void BindAbilitySystemDelegates() override;
	virtual void RefreshFromAbilitySystem() override;

private:
	void BindWeaponComponent();
	void UnbindWeaponComponent();
	TSubclassOf<UUserWidget> ResolveCrosshairClass() const;
	void RefreshCrosshair();

	void HandleEquippedWeaponChanged(ANF_WeaponBase* NewWeapon);
	void HandleZoomActiveChanged(bool bZoomActive);
	void HandleLocalShotFired(ANF_WeaponBase* FiredWeapon);

	void BindVisibilityUIManager();
	void HandleDeadTagChanged(FGameplayTag Tag, int32 NewCount);
	void ResetPresentation();
	
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Crosshair",meta = (AllowPrivateAccess = "true"))
	ESlateVisibility CrosshairVisibility = ESlateVisibility::Hidden;
	
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Crosshair", meta = (AllowPrivateAccess = "true"))
	TSubclassOf<UUserWidget> ActiveCrosshairClass;
	
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Crosshair",meta = (AllowPrivateAccess = "true"))
	float SpreadFraction = 0.f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Crosshair|Movement", meta = (ClampMin = "1.0", Units = "cm/s"))
	float MovementReferenceSpeed = 600.f;

	UPROPERTY(EditDefaultsOnly, Category = "Crosshair|Movement", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxMovementSpread = 0.35f;

	UPROPERTY(EditDefaultsOnly, Category = "Crosshair|Movement", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AirborneSpread = 0.35f;

	UPROPERTY(EditDefaultsOnly, Category = "Crosshair|Movement", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TraversalSpread = 0.6f;

	UPROPERTY(EditDefaultsOnly, Category = "Crosshair|Movement", meta = (ClampMin = "0.0"))
	float MovementSpreadExpandSpeed = 12.f;

	UPROPERTY(EditDefaultsOnly, Category = "Crosshair|Movement", meta = (ClampMin = "0.0"))
	float MovementSpreadRecoverySpeed = 8.f;
	
	float CurrentMovementSpread = 0.f;
	
	TWeakObjectPtr<UNF_WeaponComponent> BoundWeaponComponent;
	TWeakObjectPtr<UNF_UIManagerSubsystem> VisibilityUIManager;
	
	FDelegateHandle EquippedWeaponChangedHandle;
	FDelegateHandle ZoomActiveChangedHandle;
	FDelegateHandle LocalShotFiredHandle;
	
#pragma region AimBlocked
public:
	void RefreshShotBlockedIndicator(APlayerController* OwningPlayer);

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Crosshair",meta = (AllowPrivateAccess = "true"))
	ESlateVisibility ShotBlockedVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Crosshair",meta = (AllowPrivateAccess = "true"))
	FVector2D ShotBlockedPosition = FVector2D::ZeroVector;
#pragma endregion
};
