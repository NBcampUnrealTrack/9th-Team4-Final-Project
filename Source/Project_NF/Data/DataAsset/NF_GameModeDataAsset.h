// NF_EscapeSpawnData.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_GameModeDataAsset.generated.h"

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
};