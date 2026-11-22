#include "UI/ViewModel/GamePlay/NF_ScoreboardEntryViewModel.h"

#include "AbilitySystemComponent.h"
#include "Player/Character/NF_PlayerLevelAttribute.h"
#include "Player/State/NF_PlayerState.h"

void UNF_ScoreboardEntryViewModel::BindPlayer(ANF_PlayerState* Player)
{
    UnbindPlayer();
    if (!IsValid(Player)) return;

    UE_MVVM_SET_PROPERTY_VALUE(TeamID, Player->GetNFTeamID());
    UE_MVVM_SET_PROPERTY_VALUE(PlayerName, Player->GetPlayerName());

    UAbilitySystemComponent* ASC = Player->GetAbilitySystemComponent();
    if (!IsValid(ASC)) return;
    BoundASC = ASC;
    
    const FGameplayAttribute Attribute = UNF_PlayerLevelAttribute::GetCurrentLevelAttribute();
    
    LevelHandle = 
        ASC->GetGameplayAttributeValueChangeDelegate(Attribute).AddUObject(this, &ThisClass::HandleLevelChanged);
    
    UE_MVVM_SET_PROPERTY_VALUE(Level, FMath::FloorToInt(ASC->GetNumericAttribute(Attribute)));
}

void UNF_ScoreboardEntryViewModel::HandleLevelChanged(const FOnAttributeChangeData& Change)
{
    UE_MVVM_SET_PROPERTY_VALUE(Level, FMath::FloorToInt(Change.NewValue));
}

void UNF_ScoreboardEntryViewModel::SetCombatStats(int32 NewKills, int32 NewDeaths)
{
    UE_MVVM_SET_PROPERTY_VALUE(KillCount, NewKills);
    UE_MVVM_SET_PROPERTY_VALUE(DeathCount, NewDeaths);
}

void UNF_ScoreboardEntryViewModel::UnbindPlayer()
{
    if (UAbilitySystemComponent* ASC = BoundASC.Get())
    {
        ASC->GetGameplayAttributeValueChangeDelegate(UNF_PlayerLevelAttribute::GetCurrentLevelAttribute()).Remove(LevelHandle);
    }
    
    LevelHandle.Reset();
    BoundASC.Reset();
}
