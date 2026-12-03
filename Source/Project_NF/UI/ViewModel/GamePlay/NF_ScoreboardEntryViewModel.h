#pragma once

#include "CoreMinimal.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_ScoreboardEntryViewModel.generated.h"

struct FGameplayTag;
class ANF_PlayerState;
class UAbilitySystemComponent;
class UNF_PlayerCosmeticDataAsset;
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

    // 플레이어 이름 글자색. 옷/미니맵과 같은 TeamColorMap의 팀 상징색을 쓴다.
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Scoreboard")
    FSlateColor TeamColor = FSlateColor(FLinearColor(0.93f, 0.95f, 0.97f, 1.0f));
    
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
    void RefreshTeamColor();
    void HandleLevelChanged(const FOnAttributeChangeData& Change);
    void HandleDeadTagChanged(FGameplayTag Tag, int32 NewCount);
    
    TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
    TWeakObjectPtr<ANF_PlayerState> BoundPlayer;

    UPROPERTY(Transient)
    TObjectPtr<UNF_PlayerCosmeticDataAsset> TeamColorDataAsset;
    
    FDelegateHandle LevelHandle;
    FDelegateHandle CombatStatsHandle;
    FDelegateHandle DeadTagHandle;
};
