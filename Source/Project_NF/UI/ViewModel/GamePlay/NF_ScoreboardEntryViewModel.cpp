#include "UI/ViewModel/GamePlay/NF_ScoreboardEntryViewModel.h"

#include "AbilitySystemComponent.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "Player/Character/NF_PlayerLevelAttribute.h"
#include "Player/State/NF_PlayerState.h"

void UNF_ScoreboardEntryViewModel::BindPlayer(ANF_PlayerState* Player)
{
    UnbindPlayer();
    if (!IsValid(Player)) return;

    UE_MVVM_SET_PROPERTY_VALUE(TeamID, Player->GetNFTeamID());
    UE_MVVM_SET_PROPERTY_VALUE(PlayerName, Player->GetPlayerName());
    
    BoundPlayer = Player;
    CombatStatsHandle = Player->OnScoreboardDataChanged.AddUObject(this, &ThisClass::RefreshCombatStats);
    RefreshCombatStats();
    
    UAbilitySystemComponent* ASC = Player->GetAbilitySystemComponent();
    if (!IsValid(ASC)) return;
    
    BoundASC = ASC;
    
    DeadTagHandle = 
        ASC->RegisterGameplayTagEvent(NFTag_LifeState::State_Life_Dead).AddUObject(this, &ThisClass::HandleDeadTagChanged);
    UE_MVVM_SET_PROPERTY_VALUE(bIsDead, ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead));
    
    const FGameplayAttribute Attribute = UNF_PlayerLevelAttribute::GetCurrentLevelAttribute();
    
    LevelHandle = ASC->GetGameplayAttributeValueChangeDelegate(Attribute).AddUObject(this, &ThisClass::HandleLevelChanged);
    UE_MVVM_SET_PROPERTY_VALUE(Level, FMath::FloorToInt(ASC->GetNumericAttribute(Attribute)));
}

void UNF_ScoreboardEntryViewModel::HandleLevelChanged(const FOnAttributeChangeData& Change)
{
    UE_MVVM_SET_PROPERTY_VALUE(Level, FMath::FloorToInt(Change.NewValue));
}

void UNF_ScoreboardEntryViewModel::HandleDeadTagChanged(FGameplayTag Tag, int32 NewCount)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsDead, NewCount > 0);
}

void UNF_ScoreboardEntryViewModel::RefreshCombatStats()
{
    const ANF_PlayerState* Player = BoundPlayer.Get();
    if (!IsValid(Player)) return;

    const FNF_MatchCombatStats& Stats = Player->GetMatchCombatStats();
    UE_MVVM_SET_PROPERTY_VALUE(KillCount, Stats.KillCount);
    UE_MVVM_SET_PROPERTY_VALUE(AssistCount, Stats.AssistCount);
    UE_MVVM_SET_PROPERTY_VALUE(DeathCount, Stats.DeathCount);
}

void UNF_ScoreboardEntryViewModel::UnbindPlayer()
{
    if (UAbilitySystemComponent* ASC = BoundASC.Get())
    {
        ASC->GetGameplayAttributeValueChangeDelegate(UNF_PlayerLevelAttribute::GetCurrentLevelAttribute()).Remove(LevelHandle);
    }
    if (ANF_PlayerState* Player = BoundPlayer.Get())
    {
        Player->OnScoreboardDataChanged.Remove(CombatStatsHandle);
    }
    CombatStatsHandle.Reset();
    BoundPlayer.Reset();
    LevelHandle.Reset();
    BoundASC.Reset();
}
