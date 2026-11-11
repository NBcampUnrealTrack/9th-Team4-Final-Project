#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_InteractionPopUpDataAsset.generated.h"

class UUserWidget;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_InteractionPopUpDataAsset : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "InteractionPopUp")
    TSubclassOf<UUserWidget> PopUpWidgetClass;
    
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "InteractionPopUp")
    bool bDrawAtDesiredSize = false;

    // 원하는 크기를 사용하지 않을 때 적용할 표시 크기
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "InteractionPopUp",
        meta = (EditCondition = "!bDrawAtDesiredSize",ClampMin = "1.0", UIMin = "1.0"))
    FVector2D DrawSize = FVector2D(48.0f, 48.0f);
};
