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
};
