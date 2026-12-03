#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/IUserObjectListEntry.h"
#include "NF_ScoreboardRowWidget.generated.h"

class UImage;
class USizeBox;

UCLASS(Blueprintable)
class PROJECT_NF_API UNF_ScoreboardRowWidget : public UUserWidget, public IUserObjectListEntry
{
    GENERATED_BODY()

protected:
    virtual void NativeOnListItemObjectSet(UObject* ListItemObject) override;
    virtual void NativeOnEntryReleased() override;

    // 팀이 바뀌는 첫 행 위쪽에 표시되는 팀 구분선.
    // WBP의 MVVM 바인딩(bShowTeamDivider -> Visibility)이 접근하므로 BlueprintReadOnly가 필요하다.
    UPROPERTY(BlueprintReadOnly, Category = "NF|UI|Scoreboard", meta = (BindWidgetOptional))
    TObjectPtr<UImage> IMG_TeamDivider;

    // 팀 구분선 아래로 행 내용을 띄우는 간격. 구분선이 보이는 행만 이만큼 높아진다.
    UPROPERTY(EditDefaultsOnly, Category = "NF|UI|Scoreboard", meta = (ClampMin = "0.0"))
    float TeamDividerGap = 12.0f;

private:
    void ApplyTeamDividerGap(bool bShowDivider);

    // 디자이너에서 지정한 원래 행 높이와 여백. 행이 재사용되므로 처음 값을 기억해 둔다.
    bool bCachedBaseLayout = false;
    float BaseRowHeight = 0.0f;
    TArray<FMargin> BasePaddings;
};
