#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_TeamSignDataAsset.generated.h"

class UNF_TeamSignWidget;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_TeamSignDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Team Sign")
	TSubclassOf<UNF_TeamSignWidget> WidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Team Sign|Size")
	bool bDrawAtDesiredSize = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Team Sign|Size",
		meta = (EditCondition = "!bDrawAtDesiredSize", ClampMin = "1.0", UIMin = "1.0"))
	FVector2D DrawSize = FVector2D(24.0f, 24.0f);
};
