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
    
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed|Size")
    bool bDrawAtDesiredSize = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed|Size",
        meta = (EditCondition = "!bDrawAtDesiredSize",ClampMin = "1.0", UIMin = "1.0"))
    FVector2D DrawSize = FVector2D(200.0f, 50.0f);
};
