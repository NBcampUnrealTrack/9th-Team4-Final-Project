// NF_EscapeSpawnData.h
#pragma once

#include "CoreMinimal.h"
#include "Core/Spawn/NF_FieldShopSpawnPoint.h"
#include "Common/Data/Struct/NF_UINotificationDurations.h"
#include "Engine/DataAsset.h"
#include "NF_1v1GameModeDataAsset.generated.h"

class ANF_BuildShopZone;
class ANF_EscapeZone;

UCLASS()
class PROJECT_NF_API UNF_1v1GameModeDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	// Build 시작 후 누적 이탈 인원이 이 값에 도달하면 매치를 중단한다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Match|Departure", meta = (ClampMin = "1"))
	int32 DepartureLimit = 1;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Respawn", meta = (ClampMin = "0.1", ForceUnits = "s"))
	float RespawnDelaySeconds = 10.0f;
	

	UPROPERTY(EditDefaultsOnly, Category = "NF|Match|UI")
	FNF_UINotificationDurations UINotificationDurations;
	

	UPROPERTY(EditDefaultsOnly, Category = "NF|Match|Phase", meta = (ClampMin = "1.0", ForceUnits = "s"))
	float WaitingDuration = 90.0f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Match|Phase", meta = (ClampMin = "0.1", ForceUnits = "s"))
	float BuildDuration = 60.0f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Match|Phase", meta = (ClampMin = "0.1", ForceUnits = "s"))
	float FarmingDuration = 600.0f;
	

	UPROPERTY(EditDefaultsOnly, Category = "NF|Escape")
	TSubclassOf<ANF_EscapeZone> EscapeZoneClass;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Escape", meta = (ClampMin = "1.0", Units = "cm"))
	float EscapeZoneRadius = 150.0f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Escape", meta = (ClampMin = "1"))
	int32 RequiredSpawnPointCount = 2; //배치해야하는 탈출존 후보지 개수 (실제 배치된 포인트 개수와 다르면 탈출문 생성 실패)
	
	
	UPROPERTY(EditDefaultsOnly, Category = "NF|FieldShop")
	TSubclassOf<ANF_FieldShopSpawnPoint> FieldShopSpawnPointClass =ANF_FieldShopSpawnPoint::StaticClass();

	UPROPERTY(EditDefaultsOnly, Category = "NF|FieldShop")
	TSubclassOf<ANF_BuildShopZone> FieldShopClass;

	UPROPERTY(EditDefaultsOnly, Category = "NF|FieldShop", meta = (ClampMin = "0"))
	int32 MinFieldShopCount = 2;

	UPROPERTY(EditDefaultsOnly, Category = "NF|FieldShop", meta = (ClampMin = "0"))
	int32 MaxFieldShopCount = 2;
	
	
	UPROPERTY(EditDefaultsOnly,Category = "NF|MatchResult",meta = (ClampMin = "0.1"))
	float ResultDisplayDuration = 120.0f;
	
};
