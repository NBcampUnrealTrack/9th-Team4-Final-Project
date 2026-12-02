#include "UI/ViewModel/GamePlay/NF_ScoreboardViewModel.h"

#include "Core/NF_GameState.h"
#include "Player/State/NF_PlayerState.h"

void UNF_ScoreboardViewModel::OpenScoreboard(ANF_GameState* GameState)
{
    if (BoundGameState.Get() != GameState) {CloseScoreboard();}
    if (!IsValid(GameState)) return;

    if (!BoundGameState.IsValid())
    {
        BoundGameState = GameState;
        GameState->OnTeamRosterChanged.AddUObject(this, &ThisClass::RebuildEntries);
    }
    RebuildEntries();
}

void UNF_ScoreboardViewModel::RebuildEntries()
{
    ANF_GameState* GameState = BoundGameState.Get();
    if (!IsValid(GameState)) return;

    TArray<ANF_PlayerState*> Players;
    
    for (APlayerState* State : GameState->PlayerArray)
    {
        ANF_PlayerState* Player = Cast<ANF_PlayerState>(State);
        if (IsValid(Player) && !Player->IsOnlyASpectator())
        {
            Players.Add(Player);
        }
    }
    
    Players.Sort([](const ANF_PlayerState& A, const ANF_PlayerState& B)
    {
        if (A.GetNFTeamID() == B.GetNFTeamID())
        {
            return A.GetPlayerId() < B.GetPlayerId();
        }
        return A.GetNFTeamID() < B.GetNFTeamID();
    });

    ReleaseEntries();
    for (ANF_PlayerState* Player : Players)
    {
        UNF_ScoreboardEntryViewModel* Entry = NewObject<UNF_ScoreboardEntryViewModel>(this);
        Entry->BindPlayer(Player);

        if (!Entries.IsEmpty())
        {
            Entry->bShowTeamDivider = Entries.Last()->TeamID != Entry->TeamID;
        }

        Entries.Add(Entry);
    }
    
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Entries);
    OnEntriesChanged.Broadcast();
}

void UNF_ScoreboardViewModel::ReleaseEntries()
{
    for (UNF_ScoreboardEntryViewModel* Entry : Entries)
    {
        Entry->UnbindPlayer();
    }
    Entries.Reset();
}

void UNF_ScoreboardViewModel::CloseScoreboard()
{
    if (ANF_GameState* GameState = BoundGameState.Get())
    {
        GameState->OnTeamRosterChanged.RemoveAll(this);
    }
    
    BoundGameState.Reset();
    if (Entries.IsEmpty()) return;

    ReleaseEntries();
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Entries);
    OnEntriesChanged.Broadcast();
}

void UNF_ScoreboardViewModel::OnDeinitializeViewModel()
{
    CloseScoreboard();
    Super::OnDeinitializeViewModel();
}
