#pragma once

#include "CoreMinimal.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_ScoreboardEntryViewModel.generated.h"

class ANF_PlayerState;
class UAbilitySystemComponent;
struct FOnAttributeChangeData;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_ScoreboardEntryViewModel : public UNF_ViewModelBase
{
    GENERATED_BODY()

public:
    void BindPlayer(ANF_PlayerState* Player);
    void UnbindPlayer();
    void SetCombatStats(int32 NewKills, int32 NewDeaths);

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    int32 TeamID = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    FString PlayerName;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    int32 Level = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    int32 KillCount = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    int32 DeathCount = 0;

private:
    void HandleLevelChanged(const FOnAttributeChangeData& Change);
    TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
    FDelegateHandle LevelHandle;
};
