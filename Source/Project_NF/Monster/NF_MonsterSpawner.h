#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NF_MonsterSpawner.generated.h"

class ANF_Monster;
class AActor;
class USceneComponent;
struct FNF_MatchState;

UCLASS()
class PROJECT_NF_API ANF_MonsterSpawner : public AActor
{
	GENERATED_BODY()
	
public:	
	ANF_MonsterSpawner();
	
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void HandleMonsterDied(ANF_Monster* DeadMonster);

	void SpawnInitialMonsters();
	bool SpawnMonster();
	void ScheduleRespawn(float Delay);
	void SpawnPendingMonster();

	bool TryAlertGuardGroup(AActor* DamageSource);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
		Category = "NF|Monster|Spawner")
	TObjectPtr<USceneComponent> SpawnRootComponent;
		
	// 비동기로딩
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "NF|Monster|Spawner")
	TArray<TSoftClassPtr<ANF_Monster>> FarmingMonsterClasses;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly,
		Category = "NF|Monster|Spawner",
		meta = (ClampMin = "0"))
	int32 InitialSpawnCount = 3;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly,
		Category = "NF|Monster|Spawner",
		meta = (ClampMin = "1"))
	int32 MaxAliveCount = 3;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly,
		Category = "NF|Monster|Spawner",
		meta = (ClampMin = "50.0", ToolTip = "Spawner origin around which valid NavMesh points are sampled."))
	float SpawnRadius = 220.0f;

	// 피격 어그로 만료 시 귀환 여부를 판정하는 스포너 중심의 수평 반경
	UPROPERTY(EditAnywhere, BlueprintReadOnly,
		Category = "NF|Monster|Spawner",
		meta = (ClampMin = "0.0", Units = "cm"))
	float PatrolRadius = 500.0f;

	/** Keeps the initial group from spawning on top of itself. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly,
		Category = "NF|Monster|Spawner",
		meta = (ClampMin = "0.0", ToolTip = "Minimum 2D separation between living monsters from this spawner."))
	float MinimumSpawnSeparation = 800.0f;

	/** Number of NavMesh candidates tried before this spawn request gives up safely. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly,
		Category = "NF|Monster|Spawner",
		meta = (ClampMin = "1", ClampMax = "50"))
	int32 MaxSpawnLocationAttempts = 12;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly,
		Category = "NF|Monster|Spawner")
	bool bRespawnEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly,
		Category = "NF|Monster|Spawner",
		meta = (ClampMin = "0.0", Units = "s",
			ToolTip = "Seconds from each monster's death to its first respawn attempt. Zero schedules the attempt for the next tick."))
	float RespawnDelay = 90.0f;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly,
		Category = "NF|Monster|Guard")
	bool bIsGuardSpawner = false;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly,
		Category = "NF|Monster|Guard")
	TObjectPtr<AActor> GuardFocusActor;

	/** Places guard monsters in evenly spaced slots around GuardFocusActor. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly,
		Category = "NF|Monster|Guard")
	bool bUseGuardFormation = true;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly,
		Category = "NF|Monster|Guard",
		meta = (ClampMin = "50.0", Units = "cm"))
	float GuardFormationRadius = 150.0f;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly,
		Category = "NF|Monster|Guard",
		meta = (Units = "deg"))
	float GuardFormationStartAngleDegrees = 0.0f;

	/** Accept a nearby projected NavMesh point only when it remains on the formation ring. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly,
		Category = "NF|Monster|Guard",
		meta = (ClampMin = "0.0", Units = "cm"))
	float GuardFormationRadiusTolerance = 100.0f;

	UPROPERTY(Transient)
	TSet<TObjectPtr<ANF_Monster>> AliveMonsters;

private:
	bool IsSpawnLocationSeparated(const FVector& CandidateLocation) const;
	bool FindSafeSpawnLocation(TSubclassOf<ANF_Monster> MonsterClass, FVector& OutSpawnLocation) const;
	bool FindGuardFormationSpawnLocation(
		TSubclassOf<ANF_Monster> MonsterClass,
		int32 SlotSearchOffset,
		FVector& OutSpawnLocation,
		int32& OutSlotIndex) const;
	TSubclassOf<ANF_Monster> GetRandomMonsterClass() const;

	int32 PendingInitialSpawnCount = 0;
	FTimerHandle InitialSpawnRetryTimerHandle;

	TMap<TObjectPtr<ANF_Monster>, int32> GuardFormationSlots;
	
	// 비동기로딩
	void HandleMatchStateChanged(FNF_MatchState& NewState);
	void StartInitialSpawnOnce();

	bool bInitialSpawnStarted = false;
};
