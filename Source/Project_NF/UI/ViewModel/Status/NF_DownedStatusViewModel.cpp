#include "UI/ViewModel/Status/NF_DownedStatusViewModel.h"

#include "AbilitySystemComponent.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"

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

    BindAttributeChanged(UNF_PlayerStatusAttribute::GetReviveProgressAttribute(),AttributeDelegate);
    BindAttributeChanged(UNF_PlayerStatusAttribute::GetReviveDurationAttribute(),AttributeDelegate);
    
    const auto TagDelegate = 
        FOnGameplayEffectTagCountChanged::FDelegate::CreateUObject(this, &ThisClass::HandleLifeTagChanged);

    BindGameplayTagChanged(NFTag_LifeState::State_Life_Downed, TagDelegate);
    BindGameplayTagChanged(NFTag_LifeState::State_Life_Dead, TagDelegate);
    BindGameplayTagChanged(NFTag_LifeState::State_Life_Revive,TagDelegate);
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
    float NewRevivePercent = 0.0f;

    bool bNewShowDownedHealth = false;
    bool bNewShowReviveProgress = false;

    if (IsValid(ASC))
    {
        const bool bIsDowned =ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed);
        const bool bIsDead =ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
        const bool bIsBeingRevived =ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Revive);

        // 기존 기절 체력 바 처리.
        const bool bHasDownedAttributes =
            ASC->HasAttributeSetForAttribute(UNF_PlayerStatusAttribute::GetDownedHealthAttribute()) &&
            ASC->HasAttributeSetForAttribute(UNF_PlayerStatusAttribute::GetMaxDownedHealthAttribute());

        if (bHasDownedAttributes)
        {
            const float CurrentHealth =ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetDownedHealthAttribute());
            const float MaxHealth =ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetMaxDownedHealthAttribute());

            if (MaxHealth > 0.0f)
            {
                NewHealthPercent = FMath::Clamp(CurrentHealth / MaxHealth,0.0f,1.0f);
            }

            bNewShowDownedHealth =bViewerAllowed && bIsDowned && !bIsDead;
        }

        // 추가: 소생 진행 바 처리.
        const bool bHasReviveAttributes =
            ASC->HasAttributeSetForAttribute(UNF_PlayerStatusAttribute::GetReviveProgressAttribute()) &&
            ASC->HasAttributeSetForAttribute(UNF_PlayerStatusAttribute::GetReviveDurationAttribute());

        if (bHasReviveAttributes &&bNewShowDownedHealth &&bIsBeingRevived)
        {
            const float Progress =ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetReviveProgressAttribute());
            const float Duration =ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetReviveDurationAttribute());

            if (Duration > 0.0f)
            {
                NewRevivePercent = FMath::Clamp(Progress / Duration,0.0f,1.0f);
                bNewShowReviveProgress = true;
            }
        }
    }
    
    UE_MVVM_SET_PROPERTY_VALUE(HealthPercent, NewHealthPercent);
    UE_MVVM_SET_PROPERTY_VALUE(RevivePercent, NewRevivePercent);

    UE_MVVM_SET_PROPERTY_VALUE(bShowDownedHealth,bNewShowDownedHealth);
    UE_MVVM_SET_PROPERTY_VALUE(bShowReviveProgress,bNewShowReviveProgress);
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
    UE_MVVM_SET_PROPERTY_VALUE(RevivePercent, 0.0f);
    UE_MVVM_SET_PROPERTY_VALUE(bShowDownedHealth, false);
    UE_MVVM_SET_PROPERTY_VALUE(bShowReviveProgress, false);
}
