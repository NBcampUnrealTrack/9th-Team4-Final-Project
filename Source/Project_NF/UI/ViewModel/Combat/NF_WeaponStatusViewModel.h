#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateColor.h"
#include "Components/SlateWrapperTypes.h"
#include "UI/ViewModel/Base/NF_GASViewModelBase.h"
#include "NF_WeaponStatusViewModel.generated.h"

class ANF_WeaponBase;
class UNF_WeaponComponent;
class APlayerController;
class UNF_InteractionPopUpComponent;
class UNF_WeaponUIDataAsset;
class UTexture2D;

// 클라이언트 무기 변경 알림을 구독하여 HUD 바인딩에 제공한다.
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_WeaponStatusViewModel : public UNF_GASViewModelBase
{
	GENERATED_BODY()
protected:
	virtual void OnInitializeViewModel() override;
	virtual void OnViewModelContextChanged() override;
	virtual void OnDeinitializeViewModel() override;
	
public:
	UFUNCTION(BlueprintPure, FieldNotify, Category = "NF|UI|Weapon")
	FText GetMagazineAmmoText() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "NF|UI|Weapon")
	FText GetMagazineSizeText() const;

	// 실루엣이 없으면 Image가 흰 사각형으로 보이지 않도록 숨긴다.
	UFUNCTION(BlueprintPure, FieldNotify, Category = "NF|UI|Weapon")
	ESlateVisibility GetWeaponSilhouetteVisibility() const;


protected:

	virtual void BindAbilitySystemDelegates() override;
	virtual void RefreshFromAbilitySystem() override;

private:
	void BindWeaponComponent();
	void UnbindWeaponComponent();
	void SetObservedWeapon(ANF_WeaponBase* NewWeapon);
	void UnbindWeapon();
	void HandleEquippedWeaponChanged(ANF_WeaponBase* NewWeapon);
	void HandleCurrentAmmoChanged(int32 NewAmmo);
	void RefreshWeapon();
	void ClearWeapon();
	void SetWeaponSilhouette(UTexture2D* NewSilhouette);
	
	TWeakObjectPtr<UNF_WeaponComponent> BoundWeaponComponent;
	TWeakObjectPtr<ANF_WeaponBase> BoundWeapon;
	
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Weapon", meta = (AllowPrivateAccess = "true"))
	FText WeaponName;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Weapon", meta = (AllowPrivateAccess = "true"))
	int32 MagazineAmmo = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Weapon", meta = (AllowPrivateAccess = "true"))
	int32 MagazineSize = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Weapon", meta = (AllowPrivateAccess = "true"))
	bool bHasWeapon = false;

	// 장착 무기 종류에 맞는 실루엣. WeaponUIData의 WeaponSilhouettes에서 조회한다.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Weapon", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTexture2D> WeaponSilhouette;

	
#pragma region Reload
public:
	UFUNCTION(BlueprintPure, FieldNotify, Category = "NF|UI|Weapon")
	FSlateColor GetMagazineAmmoColor() const;

	void SetUIData(UNF_WeaponUIDataAsset* NewData);
	
private:
	void HandleWeaponDataChanged();
	void HandleReloadPromptTagChanged(FGameplayTag Tag, int32 NewCount);
	bool ShouldShowReloadPopUp() const;
	void RefreshReloadPopUp();
	void HideReloadPopUp();
	
	TWeakObjectPtr<UNF_InteractionPopUpComponent> ShownReloadPopUp;
	TWeakObjectPtr<APlayerController> ShownReloadController;
	
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Weapon", meta = (AllowPrivateAccess = "true"))
	bool bLowAmmo = false;

	UPROPERTY(Transient)
	TObjectPtr<UNF_WeaponUIDataAsset> WeaponUIData;
#pragma endregion
};
