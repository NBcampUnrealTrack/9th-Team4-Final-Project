#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Projectiles/NF_BossHomingProjectile.h"
#include "NF_BossAirHomingMissile.generated.h"

class UNiagaraComponent;
class UStaticMeshComponent;

/**
 * Homing missile that flies through the air (the base projectile flies straight at the player and hugs the ground).
 *   1) launches upward at LaunchPitch toward the target and climbs for AscendTime without steering
 *   2) cruises CruiseHeight above the target, then dives at it inside DiveDistance (horizontal)
 *   3) steers at most TurnRate deg/s at a constant speed (InitializeProjectile Speed), so a late sidestep can dodge it
 * Explosion, damage, airborne and the lifetime explosion come from ANF_BossHomingProjectile.
 * Visuals: the base sphere is hidden; RocketMesh/Trail are attached to the root and can be rotated in the BP
 * so the rocket's nose points along the actor's +X (flight direction).
 */
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_BossAirHomingMissile : public ANF_BossHomingProjectile
{
	GENERATED_BODY()
public:
	ANF_BossAirHomingMissile();

protected:
	virtual void BeginPlay() override;
	virtual FVector CalculateNextLocation(const FVector& Start, float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|BossProjectile|Air")
	TObjectPtr<UStaticMeshComponent> RocketMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|BossProjectile|Air")
	TObjectPtr<UNiagaraComponent> Trail;

	/** Launch angle above the horizontal, toward the target. 90 = straight up. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|Air", meta = (ClampMin = "0.0", ClampMax = "90.0", Units = "deg"))
	float LaunchPitch = 65.0f;

	/** Seconds of unsteered climb right after launch. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|Air", meta = (ClampMin = "0.0", Units = "s"))
	float AscendTime = 0.5f;

	/** Height above the target the missile cruises at until it is close enough to dive. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|Air", meta = (ClampMin = "0.0", Units = "cm"))
	float CruiseHeight = 600.0f;

	/** Horizontal distance to the target at which the missile stops cruising and dives straight at it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|Air", meta = (ClampMin = "0.0", Units = "cm"))
	float DiveDistance = 1000.0f;

	/** Maximum steering rate. Lower = wider turns, easier to dodge. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|Air", meta = (ClampMin = "1.0", Units = "deg"))
	float TurnRate = 90.0f;

private:
	FVector Velocity = FVector::ZeroVector;
	float FlightTime = 0.0f;
};
