#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_MinimapRevealDataAsset.generated.h"

/** Server-owned team detection settings. HUD widgets only consume the resulting markers. */
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_MinimapRevealDataAsset : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Minimap|Nearby")
	bool bRevealNearbyEnemies = true;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Minimap|Nearby", meta = (ClampMin = "0.0", Units = "cm", EditCondition = "bRevealNearbyEnemies"))
	float NearbyEnemyRevealDistance = 2000.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Minimap|Camera")
	bool bRevealEnemiesInCameraView = true;
	// 0 = no additional distance limit. Frustum and occlusion checks still apply.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Minimap|Camera", meta = (ClampMin = "0.0", Units = "cm", EditCondition = "bRevealEnemiesInCameraView"))
	float CameraEnemyRevealMaxDistance = 0.f;
};
