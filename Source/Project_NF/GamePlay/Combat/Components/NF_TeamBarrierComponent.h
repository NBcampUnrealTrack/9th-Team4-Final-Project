#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NF_TeamBarrierComponent.generated.h"

class UPrimitiveComponent;
struct FCollisionQueryParams;

// Add to an attack-blocking deployable. Its collision profile still defines what it blocks.
UCLASS(ClassGroup = (NF), BlueprintType, meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_TeamBarrierComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UNF_TeamBarrierComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	// Call before a projectile starts moving; also handles barriers created during its flight.
	static void RegisterProjectile(UPrimitiveComponent* Collision, AActor* Attacker);
	static TArray<AActor*> GetFriendlyBarriers(const AActor* Attacker);
	static void AddFriendlyBarriersToQuery(const AActor* Attacker, FCollisionQueryParams& Params);
	// Barrier occlusion applies even to explosions that otherwise ignore ordinary world geometry.
	static bool IsAreaDamageBlocked(const AActor* Attacker, const AActor* Target,
		FVector Origin, FVector TargetPoint, ECollisionChannel Channel);
	bool AllowsAttackFrom(const AActor* Attacker) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool AllowsTeam(int32 AttackTeam) const;
	// Snapshot on the server: the barrier keeps its team after its caster dies.
	UPROPERTY(ReplicatedUsing = OnRep_Team)
	int32 TeamID = INDEX_NONE;
	UFUNCTION()
	void OnRep_Team();
	void RefreshProjectiles();
};
