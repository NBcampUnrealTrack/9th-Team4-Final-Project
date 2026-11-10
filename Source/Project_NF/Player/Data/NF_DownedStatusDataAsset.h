#pragma once

#include "CoreMinimal.h"
#include "Components/WidgetComponent.h"
#include "Engine/DataAsset.h"
#include "NF_DownedStatusDataAsset.generated.h"

class UNF_DownedStatusWidget;

/** 캐릭터 위 기절 HP 위젯의 공통 표시 설정. */
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_DownedStatusDataAsset : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed|Widget")
    TSubclassOf<UNF_DownedStatusWidget> DownedWidgetClass;

    // true: 기절한 본인과 팀원만 표시. false: 모든 플레이어에게 표시.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed|Visibility")
    bool bOnlyShowDownedHealthToTeam = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed|Layout")
    EWidgetSpace Space = EWidgetSpace::Screen;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed|Layout",
        meta = (ClampMin = "1.0", UIMin = "1.0"))
    FVector2D DrawSize = FVector2D(160.0f, 24.0f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed|Layout",
        meta = (ClampMin = "0.0", ClampMax = "1.0"))
    FVector2D Pivot = FVector2D(0.5f, 0.5f);

    // 컴포넌트가 붙은 부모 기준 위치, 회전, 크기.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed|Layout")
    FTransform RelativeTransform = FTransform::Identity;
};
