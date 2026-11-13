#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NF_BossSpawner.generated.h"

class ANF_BossBase;
class UNF_BossRegistrySubsystem;

/** Place one in the persistent battle level and assign boss Blueprints. When BossClassCandidates has entries,
 * one of them is picked at random (server) for each spawn request; otherwise BossClass is spawned. */
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_BossSpawner : public AActor
{
	GENERATED_BODY()

public:
	ANF_BossSpawner();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Fallback boss, used only when BossClassCandidates has no valid entry. */
	UPROPERTY(EditAnywhere, Category = "NF|Boss|Spawn")
	TSubclassOf<ANF_BossBase> BossClass;

	/** One of these is chosen uniformly at random on the server. Empty entries are ignored. */
	UPROPERTY(EditAnywhere, Category = "NF|Boss|Spawn")
	TArray<TSubclassOf<ANF_BossBase>> BossClassCandidates;

private:
	ANF_BossBase* SpawnBoss();
	TSubclassOf<ANF_BossBase> PickBossClass() const;
	bool HasAnyBossClass() const;
	TWeakObjectPtr<UNF_BossRegistrySubsystem> Registry;
	bool bSpawnRequested = false;
};
