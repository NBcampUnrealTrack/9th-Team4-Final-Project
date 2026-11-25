#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NF_BossSpawner.generated.h"

class ANF_BossBase;
class UNF_BossRegistrySubsystem;

/** Place one in the persistent battle level. On each spawn request the server picks one boss class at random
 * from the loaded Boss phase asset set (RequiredServerActorClasses entries deriving from ANF_BossBase). */
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_BossSpawner : public AActor
{
	GENERATED_BODY()

public:
	ANF_BossSpawner();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	ANF_BossBase* SpawnBoss();
	TSubclassOf<ANF_BossBase> PickBossClass() const;
	TWeakObjectPtr<UNF_BossRegistrySubsystem> Registry;
	bool bSpawnRequested = false;
};
