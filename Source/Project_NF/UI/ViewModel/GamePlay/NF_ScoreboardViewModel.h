#pragma once

#include "CoreMinimal.h"
#include "UI/ViewModel/GamePlay/NF_ScoreboardEntryViewModel.h"
#include "NF_ScoreboardViewModel.generated.h"

class ANF_GameState;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_ScoreboardViewModel : public UNF_ViewModelBase
{
    GENERATED_BODY()

public:
    DECLARE_EVENT(UNF_ScoreboardViewModel, FOnEntriesChanged);
    FOnEntriesChanged OnEntriesChanged;

    UFUNCTION(BlueprintCallable, Category = "Scoreboard")
    void OpenScoreboard(ANF_GameState* GameState);

    UFUNCTION(BlueprintCallable, Category = "Scoreboard")
    void CloseScoreboard();

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    TArray<TObjectPtr<UNF_ScoreboardEntryViewModel>> Entries;

protected:
    virtual void OnDeinitializeViewModel() override;

private:
    void RebuildEntries();
    void ReleaseEntries();
    TWeakObjectPtr<ANF_GameState> BoundGameState;
};
