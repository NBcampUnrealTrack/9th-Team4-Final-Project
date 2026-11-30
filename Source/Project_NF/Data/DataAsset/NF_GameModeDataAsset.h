// NF_EscapeSpawnData.h
#pragma once

#include "CoreMinimal.h"
#include "Core/Spawn/NF_FieldShopSpawnPoint.h"
#include "Engine/DataAsset.h"
#include "NF_GameModeDataAsset.generated.h"

class ANF_BuildShopZone;
class ANF_EscapeZone;

UCLASS()
class PROJECT_NF_API UNF_GameModeDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category = "NF|Escape")
	TSubclassOf<ANF_EscapeZone> EscapeZoneClass;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Escape", meta = (ClampMin = "1"))
	int32 RequiredSpawnPointCount = 4;
	
	
	UPROPERTY(EditDefaultsOnly, Category = "NF|FieldShop")
	TSubclassOf<ANF_FieldShopSpawnPoint> FieldShopSpawnPointClass =ANF_FieldShopSpawnPoint::StaticClass();

	UPROPERTY(EditDefaultsOnly, Category = "NF|FieldShop")
	TSubclassOf<ANF_BuildShopZone> FieldShopClass;

	UPROPERTY(EditDefaultsOnly, Category = "NF|FieldShop", meta = (ClampMin = "0"))
	int32 MinFieldShopCount = 4;

	UPROPERTY(EditDefaultsOnly, Category = "NF|FieldShop", meta = (ClampMin = "0"))
	int32 MaxFieldShopCount = 6;
	
	UPROPERTY(EditDefaultsOnly,Category = "NF|MatchResult",meta = (ClampMin = "0.1"))
	float ResultDisplayDuration = 120.0f;
};