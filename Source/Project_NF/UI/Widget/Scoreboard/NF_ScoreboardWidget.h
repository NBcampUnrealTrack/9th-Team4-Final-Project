#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_ScoreboardWidget.generated.h"

class UNF_ScoreboardViewModel;
class UListView;

UCLASS(Blueprintable)
class PROJECT_NF_API UNF_ScoreboardWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Scoreboard")
    void ShowBoard();

    UFUNCTION(BlueprintCallable, Category = "Scoreboard")
    void HideBoard();

protected:
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UListView> ScoreboardList;

    virtual void NativeDestruct() override;

private:
    void RefreshRows();

    UPROPERTY(Transient)
    TObjectPtr<UNF_ScoreboardViewModel> Board;
};
