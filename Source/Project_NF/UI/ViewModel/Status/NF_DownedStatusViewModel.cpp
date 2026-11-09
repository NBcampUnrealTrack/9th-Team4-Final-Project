#include "UI/ViewModel/Status/NF_DownedStatusViewModel.h"

#include "AbilitySystemComponent.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"

void UNF_DownedStatusViewModel::SetViewerAllowed(bool bInViewerAllowed)
{
    if (bViewerAllowed == bInViewerAllowed) return;

    bViewerAllowed = bInViewerAllowed;
    RefreshFromAbilitySystem();
}

void UNF_DownedStatusViewModel::BindAbilitySystemDelegates()
{
    const auto AttributeDelegate = 
        FOnGameplayAttributeValueChange::FDelegate::CreateUObject(this, &ThisClass::HandleAttributeChanged);

    BindAttributeChanged(UNF_PlayerStatusAttribute::GetDownedHealthAttribute(), AttributeDelegate);
    BindAttributeChanged(UNF_PlayerStatusAttribute::GetMaxDownedHealthAttribute(), AttributeDelegate);

    const auto TagDelegate = 
        FOnGameplayEffectTagCountChanged::FDelegate::CreateUObject(this, &ThisClass::HandleLifeTagChanged);

    BindGameplayTagChanged(NFTag_LifeState::State_Life_Downed, TagDelegate);
    BindGameplayTagChanged(NFTag_LifeState::State_Life_Dead, TagDelegate);
}

void UNF_DownedStatusViewModel::HandleAttributeChanged(const FOnAttributeChangeData& Data)
{
    RefreshFromAbilitySystem();
}

void UNF_DownedStatusViewModel::HandleLifeTagChanged(FGameplayTag Tag, int32 NewCount)
{
    RefreshFromAbilitySystem();
}

void UNF_DownedStatusViewModel::RefreshFromAbilitySystem()
{
    UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
    float NewHealthPercent = 0.0f;
    bool bNewShowDownedHealth = false;

    if (IsValid(ASC) &&
        ASC->HasAttributeSetForAttribute(UNF_PlayerStatusAttribute::GetDownedHealthAttribute()) &&
        ASC->HasAttributeSetForAttribute(UNF_PlayerStatusAttribute::GetMaxDownedHealthAttribute()))
    {
        const float CurrentHealth = ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetDownedHealthAttribute());
        const float MaxHealth = ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetMaxDownedHealthAttribute());

        if (MaxHealth > 0.0f)
        {
            NewHealthPercent = FMath::Clamp(CurrentHealth / MaxHealth, 0.0f, 1.0f);
        }

        const bool bIsDowned = ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed);
        const bool bIsDead = ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
        bNewShowDownedHealth = bViewerAllowed && bIsDowned && !bIsDead;
    }

    UE_MVVM_SET_PROPERTY_VALUE(HealthPercent, NewHealthPercent);
    UE_MVVM_SET_PROPERTY_VALUE(bShowDownedHealth, bNewShowDownedHealth);
}

void UNF_DownedStatusViewModel::OnViewModelContextChanged()
{
    Super::OnViewModelContextChanged();

    // 부모는 ASC가 없으면 갱신하지 않으므로 이전 표시 값을 정리한다.
    if (!IsValid(GetAbilitySystemComponent()))
    {
        RefreshFromAbilitySystem();
    }
}

void UNF_DownedStatusViewModel::OnDeinitializeViewModel()
{
    Super::OnDeinitializeViewModel();
    bViewerAllowed = false;
    UE_MVVM_SET_PROPERTY_VALUE(HealthPercent, 0.0f);
    UE_MVVM_SET_PROPERTY_VALUE(bShowDownedHealth, false);
}
