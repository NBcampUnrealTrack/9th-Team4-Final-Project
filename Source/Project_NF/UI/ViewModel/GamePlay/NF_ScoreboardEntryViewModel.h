#pragma once

#include "CoreMinimal.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_ScoreboardEntryViewModel.generated.h"

struct FGameplayTag;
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

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    int32 TeamID = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    FString PlayerName;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    bool bIsDead = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    int32 Level = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    int32 KillCount = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    int32 DeathCount = 0;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    int32 AssistCount = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    bool bShowTeamDivider = false;
    
private:
    void RefreshCombatStats();
    void HandleLevelChanged(const FOnAttributeChangeData& Change);
    void HandleDeadTagChanged(FGameplayTag Tag, int32 NewCount);
    
    TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
    TWeakObjectPtr<ANF_PlayerState> BoundPlayer;
    
    FDelegateHandle LevelHandle;
    FDelegateHandle CombatStatsHandle;
    FDelegateHandle DeadTagHandle;
};
