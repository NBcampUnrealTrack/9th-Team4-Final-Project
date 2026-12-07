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
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Team Sign|Visibility",meta = (ClampMin = "0.0", Units = "m"))
	float NormalVisibleDistanceMeters = 25.0f;

	// 마지막 공격 또는 피격 이후 원거리에서도 보이는 시간. 0이면 전투 노출을 끈다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Team Sign|Visibility",meta = (ClampMin = "0.0", Units = "s"))
	float CombatRevealDurationSeconds = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Team Sign|Visibility",meta = (ClampMin = "0.02", Units = "s"))
	float VisibilityRefreshIntervalSeconds = 0.1f;
};
