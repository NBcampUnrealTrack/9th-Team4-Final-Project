#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/DataAsset.h"
#include "NF_BaseMarkerDataAsset.generated.h"

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_BaseMarkerDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Build Shop|Marker")
	TSubclassOf<UUserWidget> WidgetClass;

	// 월드에서 표식 한 변의 길이
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Build Shop|Marker",meta = (ClampMin = "1.0", Units = "cm"))
	float WorldWidthCm = 150.0f;

	// 빌드샵 원점 기준 표식 중심의 높이
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Build Shop|Marker",meta = (Units = "cm"))
	float HeightOffsetCm = 300.0f;
	
};