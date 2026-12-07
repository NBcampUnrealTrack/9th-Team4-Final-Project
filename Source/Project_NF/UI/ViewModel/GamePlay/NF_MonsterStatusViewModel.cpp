// Fill out your copyright notice in the Description page of Project Settings.


#include "NF_MonsterStatusViewModel.h"

#include "Enemy/Boss/GAS/Attribute/NF_BossAttributeSet.h"
#include "Enemy/Monster/GAS/Attribute/NF_MonsterAttributeSet.h"
#include "Engine/Texture2D.h"
#include "UI/Data/DataAsset/NF_BossUIDataAsset.h"

void UNF_MonsterStatusViewModel::SetObservedUnit(
	UAbilitySystemComponent* InAbilitySystemComponent,const FText& InUnitName)
{
	ClearObservedUnit();

	if (!IsValid(InAbilitySystemComponent))return;

	ObservedAbilitySystemComponent = InAbilitySystemComponent;

	if (!ResolveHealthAttributes())
	{
		ClearObservedUnit();
		return;
	}

	SetUnitName(InUnitName);

	BindAbilitySystemDelegates();
	RefreshFromAbilitySystem();
	
	UE_MVVM_SET_PROPERTY_VALUE(bStatusVisible, true);
}

void UNF_MonsterStatusViewModel::SetUnitName(const FText& InUnitName)
{
	UE_MVVM_SET_PROPERTY_VALUE(UnitName, InUnitName);
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetUnitName);
}

void UNF_MonsterStatusViewModel::SetStatusSnapshot(const FText& InUnitName, float InHealth, float InMaxHealth)
{
	if (ObservedAbilitySystemComponent.IsValid())
	{
		UnbindAbilitySystemDelegates();
		ObservedAbilitySystemComponent.Reset();
		HealthAttribute = FGameplayAttribute();
		MaxHealthAttribute = FGameplayAttribute();
	}

	if (!UnitName.EqualTo(InUnitName))
	{
		SetUnitName(InUnitName);
	}
	UpdateHealth(InHealth, InMaxHealth);
	UE_MVVM_SET_PROPERTY_VALUE(bStatusVisible, true);
}

void UNF_MonsterStatusViewModel::ClearObservedUnit()
{
	UnbindAbilitySystemDelegates();

	ObservedAbilitySystemComponent.Reset();
	HealthAttribute = FGameplayAttribute();
	MaxHealthAttribute = FGameplayAttribute();

	UE_MVVM_SET_PROPERTY_VALUE(bStatusVisible, false);

	SetUnitName(FText::GetEmpty());
	UpdateHealth(0.0f, 0.0f);

	ObservedUnitClass.Reset();
	RefreshUnitIcon();
}

void UNF_MonsterStatusViewModel::SetUnitClass(const UClass* NewUnitClass)
{
	ObservedUnitClass = NewUnitClass;
	RefreshUnitIcon();
}

void UNF_MonsterStatusViewModel::SetBossUIData(UNF_BossUIDataAsset* NewData)
{
	BossUIData = NewData;
	RefreshUnitIcon();
}

void UNF_MonsterStatusViewModel::RefreshUnitIcon()
{
	UTexture2D* NewIcon = nullptr;
	if (IsValid(BossUIData))
	{
		NewIcon = BossUIData->FindBossIcon(ObservedUnitClass.Get());
	}

	if (UE_MVVM_SET_PROPERTY_VALUE(UnitIcon, NewIcon))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetUnitIconVisibility);
	}
}

ESlateVisibility UNF_MonsterStatusViewModel::GetUnitIconVisibility() const
{
	return IsValid(UnitIcon) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden;
}

void UNF_MonsterStatusViewModel::BeginDestroy()
{
	UnbindAbilitySystemDelegates();

	Super::BeginDestroy();
}

bool UNF_MonsterStatusViewModel::ResolveHealthAttributes()
{
	UAbilitySystemComponent* ASC = ObservedAbilitySystemComponent.Get();

	if (!IsValid(ASC)){return false;}

	const FGameplayAttribute MonsterHealthAttribute =UNF_MonsterAttributeSet::GetHealthAttribute();
	const FGameplayAttribute MonsterMaxHealthAttribute =UNF_MonsterAttributeSet::GetMaxHealthAttribute();

	if (ASC->HasAttributeSetForAttribute(MonsterHealthAttribute)
		&& ASC->HasAttributeSetForAttribute(MonsterMaxHealthAttribute))
	{
		HealthAttribute = MonsterHealthAttribute;
		MaxHealthAttribute = MonsterMaxHealthAttribute;

		return true;
	}

	const FGameplayAttribute BossHealthAttribute =UNF_BossAttributeSet::GetHealthAttribute();
	const FGameplayAttribute BossMaxHealthAttribute =UNF_BossAttributeSet::GetMaxHealthAttribute();

	if (ASC->HasAttributeSetForAttribute(BossHealthAttribute)
		&& ASC->HasAttributeSetForAttribute(BossMaxHealthAttribute))
	{
		HealthAttribute = BossHealthAttribute;
		MaxHealthAttribute = BossMaxHealthAttribute;

		return true;
	}

	return false;
}

void UNF_MonsterStatusViewModel::BindAbilitySystemDelegates()
{
	UAbilitySystemComponent* ASC = ObservedAbilitySystemComponent.Get();

	if (!IsValid(ASC))return;

	HealthChangedDelegateHandle =
		ASC->GetGameplayAttributeValueChangeDelegate(HealthAttribute)
		.AddUObject(this, &ThisClass::HandleHealthAttributeChanged);

	MaxHealthChangedDelegateHandle =
		ASC->GetGameplayAttributeValueChangeDelegate(MaxHealthAttribute)
		.AddUObject(this, &ThisClass::HandleHealthAttributeChanged);
}

void UNF_MonsterStatusViewModel::UnbindAbilitySystemDelegates()
{
	UAbilitySystemComponent* ASC = ObservedAbilitySystemComponent.Get();

	if (IsValid(ASC))
	{
		if (HealthChangedDelegateHandle.IsValid()&& HealthAttribute.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(HealthAttribute).Remove(HealthChangedDelegateHandle);
		}

		if (MaxHealthChangedDelegateHandle.IsValid()&& MaxHealthAttribute.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(MaxHealthAttribute).Remove(MaxHealthChangedDelegateHandle);
		}
	}

	HealthChangedDelegateHandle.Reset();
	MaxHealthChangedDelegateHandle.Reset();
}

void UNF_MonsterStatusViewModel::HandleHealthAttributeChanged(const FOnAttributeChangeData& Data)
{
	RefreshFromAbilitySystem();
}

void UNF_MonsterStatusViewModel::RefreshFromAbilitySystem()
{
	UAbilitySystemComponent* ASC = ObservedAbilitySystemComponent.Get();

	if (!IsValid(ASC)|| !HealthAttribute.IsValid()|| !MaxHealthAttribute.IsValid())
	{
		ClearObservedUnit();
		return;
	}

	UpdateHealth(
		ASC->GetNumericAttribute(HealthAttribute),
		ASC->GetNumericAttribute(MaxHealthAttribute));
}

void UNF_MonsterStatusViewModel::UpdateHealth(const float NewCurrentHealth,const float NewMaxHealth)
{
	const bool bHealthChanged = UE_MVVM_SET_PROPERTY_VALUE(CurrentHealth, FMath::Max(0.0f, NewCurrentHealth));
	const bool bMaxHealthChanged = UE_MVVM_SET_PROPERTY_VALUE(MaxHealth, FMath::Max(0.0f, NewMaxHealth));

	if (bHealthChanged || bMaxHealthChanged)
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetHealthPercent);
	}

}

float UNF_MonsterStatusViewModel::GetHealthPercent() const
{
	if (MaxHealth <= 0.0f) {return 0.0f;}

	return FMath::Clamp(CurrentHealth / MaxHealth, 0.0f, 1.0f);
}

FText UNF_MonsterStatusViewModel::GetUnitName() const
{
	return UnitName;
}
