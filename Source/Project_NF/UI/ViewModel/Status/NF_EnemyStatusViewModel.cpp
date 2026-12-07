#include "UI/ViewModel/Status/NF_EnemyStatusViewModel.h"

#include "AbilitySystemComponent.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"

void UNF_EnemyStatusViewModel::BindAbilitySystemDelegates()
{
	const FOnGameplayAttributeValueChange::FDelegate Delegate =
		FOnGameplayAttributeValueChange::FDelegate::CreateUObject(this, &ThisClass::HandleVitalsChanged);

	const FGameplayAttribute Attributes[] =
	{
		UNF_PlayerStatusAttribute::GetHealthAttribute(),
		UNF_PlayerStatusAttribute::GetMaxHealthAttribute(),
		UNF_PlayerStatusAttribute::GetShieldAttribute(),
		UNF_PlayerStatusAttribute::GetMaxShieldAttribute()
	};

	for (const FGameplayAttribute& Attribute : Attributes)
	{
		BindAttributeChanged(Attribute, Delegate);
	}
}

void UNF_EnemyStatusViewModel::RefreshFromAbilitySystem()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!IsValid(ASC))
	{
		UE_MVVM_SET_PROPERTY_VALUE(HealthPercent, 0.0f);
		UE_MVVM_SET_PROPERTY_VALUE(ShieldPercent, 0.0f);
		return;
	}

	const float Health = ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetHealthAttribute());
	const float MaxHealth = ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetMaxHealthAttribute());
	const float Shield = ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetShieldAttribute());
	const float MaxShield = ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetMaxShieldAttribute());

	float NewHealthPercent = 0.0f;
	float NewShieldPercent = 0.0f;

	if (MaxHealth > 0.0f)
	{
		NewHealthPercent = FMath::Clamp(Health / MaxHealth, 0.0f, 1.0f);
	}

	if (MaxShield > 0.0f)
	{
		NewShieldPercent = FMath::Clamp(Shield / MaxShield, 0.0f, 1.0f);
	}

	UE_MVVM_SET_PROPERTY_VALUE(HealthPercent, NewHealthPercent);
	UE_MVVM_SET_PROPERTY_VALUE(ShieldPercent, NewShieldPercent);
}

void UNF_EnemyStatusViewModel::HandleVitalsChanged(const FOnAttributeChangeData& Data)
{
	RefreshFromAbilitySystem();
}

void UNF_EnemyStatusViewModel::SetDisplayAllowed(bool bNewDisplayAllowed)
{
	UE_MVVM_SET_PROPERTY_VALUE(bDisplayAllowed, bNewDisplayAllowed);
}
