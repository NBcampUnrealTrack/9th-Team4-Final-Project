#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NF_BossGravityWellProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
class ANF_BossGravityWellProjectile;

DECLARE_MULTICAST_DELEGATE_TwoParams(FNF_BossGravityWellProjectileLanded, ANF_BossGravityWellProjectile*, const FVector&);

/**
 * Replicated visual projectile for the HandWalker gravity-well pattern.
 * Flies in a straight line (optionally lobbed) to a ground point chosen by the server; the server snaps it to the
 * destination after the computed travel time, broadcasts OnLanded and destroys it. It deals no damage itself.
 * Make a Blueprint child to change the mesh / attach a trail Niagara.
 */
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_BossGravityWellProjectile : public AActor
{
	GENERATED_BODY()

public:
	ANF_BossGravityWellProjectile();

	/** Server only, between SpawnActorDeferred and FinishSpawning. */
	void InitializeProjectile(const FVector& InDestination, float InSpeed);

	FNF_BossGravityWellProjectileLanded OnLanded;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server-only Blueprint hook at landing, right before the projectile is destroyed. */
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Boss|GravityWell")
	void OnProjectileLanded(FVector LandLocation);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|BossProjectile|Components")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|BossProjectile|Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|BossProjectile|Components")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

private:
	void ReachDestination();

	UPROPERTY(Replicated)
	FVector_NetQuantize Destination;

	FTimerHandle ArrivalTimer;
	bool bLanded = false;
};
