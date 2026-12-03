#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NF_FieldShopSpawnComponent.generated.h"

class ANF_BuildShopZone;
class UNF_GameModeDataAsset;

UCLASS()
class PROJECT_NF_API UNF_FieldShopSpawnComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	bool TrySpawnFieldShops(const UNF_GameModeDataAsset* Settings, FString& OutError);
	void DestroyFieldShops();

private:
	bool TryFindFieldShopSpawnLocation(const AActor& Point, FVector& OutLocation) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ANF_BuildShopZone>> SpawnedFieldShops;
};
