#include "NF_ScoreboardWidget.h"

#include "Core/Gamemodes/NF_GameState.h"
#include "Engine/World.h"
#include "UI/ViewModel/Scoreboard/NF_ScoreboardViewModel.h"
#include "Components/ListView.h"

void UNF_ScoreboardWidget::ShowBoard()
{
    UWorld* World = GetWorld();
    if (!IsValid(World)) return;

    if (!Board)
    {
        Board = NewObject<UNF_ScoreboardViewModel>(this);
        Board->OnEntriesChanged.AddUObject(this, &ThisClass::RefreshRows);
    }
    Board->OpenScoreboard(World->GetGameState<ANF_GameState>());
    SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UNF_ScoreboardWidget::RefreshRows()
{
    if (!IsValid(ScoreboardList)) return;

    ScoreboardList->ClearListItems();
    for (UNF_ScoreboardEntryViewModel* Entry : Board->Entries)
    {
        ScoreboardList->AddItem(Entry);
    }
}

void UNF_ScoreboardWidget::HideBoard()
{
    SetVisibility(ESlateVisibility::Collapsed);
    if (Board) Board->CloseScoreboard();
}

void UNF_ScoreboardWidget::NativeDestruct()
{
    HideBoard();
    Super::NativeDestruct();
}
