#include "NF_MatchResultComponent.h"

#include "Core/Component/Boss/NF_BossEncounterComponent.h"
#include "Core/Component/Boss/NF_BossResolutionComponent.h"
#include "Core/Gamemodes/NF_GameState.h"
#include "GameFramework/Actor.h"
#include "Enemy/Boss/Character/NF_BossBase.h"
#include "Player/State/NF_PlayerState.h"

void UNF_MatchResultComponent::CaptureLeavingPlayer(ANF_PlayerState* PlayerState)
{
    if (!IsValid(PlayerState) || PlayerState->IsOnlyASpectator()) return;

    const int32 PlayerId = PlayerState->GetPlayerId();
    DepartedPlayerResults.Add(PlayerId, MakePlayerResult(PlayerState));
}

float UNF_MatchResultComponent::GetMatchBossDamage(ANF_PlayerState* PlayerState) const
{
    AActor* Owner = GetOwner();
    if (!IsValid(Owner) || !IsValid(PlayerState)) {return 0.0f;}

    const UNF_BossResolutionComponent* Resolution = Owner->FindComponentByClass<UNF_BossResolutionComponent>();

    if (IsValid(Resolution) && Resolution->IsBossDefeatResolved())
    {
        const FNF_BossDefeatResult& Defeat = Resolution->GetConfirmedResult();

        for (const FNF_BossDamageContribution& Entry : Defeat.Contributions)
        {
            if (Entry.PlayerState.Get() == PlayerState) {return Entry.EffectiveDamage;}
        }

        return 0.0f;
    }

    const UNF_BossEncounterComponent* Encounter =Owner->FindComponentByClass<UNF_BossEncounterComponent>();

    if (IsValid(Encounter))
    {
        const ANF_BossBase* Boss = Encounter->GetActiveBoss();
        if (IsValid(Boss))
        {
            //return Boss->GetRecordedDamageForPlayer(PlayerState);
        }
    }

    return 0.0f;
}

FNF_MatchPlayerResult UNF_MatchResultComponent::MakePlayerResult(ANF_PlayerState* PlayerState) const
{
    const FNF_MatchCombatStats& Stats = PlayerState->GetMatchCombatStats();

    FNF_MatchPlayerResult Row;
    Row.PlayerId = PlayerState->GetPlayerId();
    Row.PlayerName = PlayerState->GetPlayerName();
    Row.TeamId = PlayerState->GetNFTeamID();
    Row.Kills = Stats.KillCount;
    Row.Deaths = Stats.DeathCount;
    Row.Assists = Stats.AssistCount;
    Row.CombatScore = Row.Kills * 3 + Row.Assists;

    const double BossDamage = GetMatchBossDamage(PlayerState);
    Row.BossDamageHundredths = FMath::RoundToInt64(BossDamage * 100.0);

    return Row;
}

void UNF_MatchResultComponent::BuildPlayerResults(const ANF_GameState& GameState,FNF_MatchResult& OutResult) const
{
    TMap<int32, FNF_MatchPlayerResult> ResultsById = DepartedPlayerResults;

    for (APlayerState* BaseState : GameState.PlayerArray)
    {
        ANF_PlayerState* PlayerState = Cast<ANF_PlayerState>(BaseState);
        if (!IsValid(PlayerState) || PlayerState->IsOnlyASpectator()) continue;

        const int32 PlayerId = PlayerState->GetPlayerId();

        if (!ResultsById.Contains(PlayerId))
        {
            ResultsById.Add(PlayerId, MakePlayerResult(PlayerState));
        }
    }

    ResultsById.GenerateValueArray(OutResult.PlayerResults);

    for (FNF_MatchPlayerResult& Row : OutResult.PlayerResults)
    {
        Row.CombatRank = 1;
        Row.BossRank = 0;

        if (Row.BossDamageHundredths > 0) {Row.BossRank = 1;}

        for (const FNF_MatchPlayerResult& Other : OutResult.PlayerResults)
        {
            if (Other.CombatScore > Row.CombatScore) {++Row.CombatRank;}
            if (Row.BossRank > 0 && Other.BossDamageHundredths > Row.BossDamageHundredths) {++Row.BossRank;}
        }
    }
}