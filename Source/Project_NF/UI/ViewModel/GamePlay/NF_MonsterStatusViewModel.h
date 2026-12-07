// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "MVVMViewModelBase.h"
#include "Components/SlateWrapperTypes.h"
#include "NF_MonsterStatusViewModel.generated.h"

class UAbilitySystemComponent;
struct FOnAttributeChangeData;
class UTexture2D;
class UNF_BossUIDataAsset;

UCLASS()
class PROJECT_NF_API UNF_MonsterStatusViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()
	
public:
	void SetObservedUnit(UAbilitySystemComponent* InAbilitySystemComponent,const FText& InUnitName);
	void SetStatusSnapshot(const FText& InUnitName, float InHealth, float InMaxHealth);

	void SetUnitName(const FText& InUnitName);
	
	void ClearObservedUnit();

	// 아이콘 조회용 클래스. SetObservedUnit 이후에 호출한다.
	void SetUnitClass(const UClass* NewUnitClass);

	void SetBossUIData(UNF_BossUIDataAsset* NewData);

	// 아이콘이 없으면 Image가 흰 사각형으로 보이지 않도록 숨긴다.
	UFUNCTION(BlueprintPure, FieldNotify, Category = "Unit|UI")
	ESlateVisibility GetUnitIconVisibility() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "Unit|UI")
	float GetHealthPercent() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "Unit|UI")
	FText GetUnitName() const;
protected:
	virtual void BeginDestroy() override;

private:
	bool ResolveHealthAttributes();
	void BindAbilitySystemDelegates();
	void UnbindAbilitySystemDelegates();
	void RefreshFromAbilitySystem();

	void HandleHealthAttributeChanged(const FOnAttributeChangeData& Data);

	void UpdateHealth(float NewCurrentHealth,float NewMaxHealth);
	void RefreshUnitIcon();

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "Unit|UI",meta = (AllowPrivateAccess = "true"))
	FText UnitName;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "Unit|UI",meta = (AllowPrivateAccess = "true"))
	float CurrentHealth = 0.0f;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "Unit|UI",meta = (AllowPrivateAccess = "true"))
	float MaxHealth = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Unit|UI",meta = (AllowPrivateAccess = "true"))
	bool bStatusVisible = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Unit|UI", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTexture2D> UnitIcon;

	UPROPERTY(Transient)
	TObjectPtr<UNF_BossUIDataAsset> BossUIData;

	TWeakObjectPtr<const UClass> ObservedUnitClass;
	
	TWeakObjectPtr<UAbilitySystemComponent> ObservedAbilitySystemComponent;

	FGameplayAttribute HealthAttribute;
	FGameplayAttribute MaxHealthAttribute;

	FDelegateHandle HealthChangedDelegateHandle;
	FDelegateHandle MaxHealthChangedDelegateHandle;
};
