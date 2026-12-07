#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NF_BossGravityWell.generated.h"

class ACharacter;
class UCurveFloat;

/**
 * Server-controlled gravity well (HandWalker gravity-well pattern). Pulls every living player inside Radius toward
 * Center while active. Gameplay only - VFX are spawned separately by the ability.
 *
 * Network model (same idea as ANF_CharacterPullActor, but with a radial force):
 *  - The server spawns this replicated actor (always relevant) and applies an additive
 *    FRootMotionSource_RadialForce with a unique InstanceName to every player's CharacterMovement.
 *  - Each owning client applies the same named source to its own locally controlled player, with the elapsed time
 *    taken from the replicated server start time. Server and client therefore simulate the same pull, so the pull
 *    is part of predicted movement instead of fighting client movement corrections.
 *  - Simulated proxies just receive normal movement replication.
 *  - The force is additive (players can still move / struggle against it) and only acts inside Radius
 *    (RadialForce checks the distance every movement tick on both sides). Z force is ignored.
 *  - StopWell (server) / actor destruction removes the source by name everywhere.
 */
UCLASS(NotBlueprintable, Transient)
class PROJECT_NF_API ANF_BossGravityWell : public AActor
{
	GENERATED_BODY()

public:
	ANF_BossGravityWell();

	/**
	 * Server only. PullStrength is the extra velocity (cm/s) toward the centre. CenterDeadZoneRatio (0..0.9, fraction of
	 * Radius) fades the force to zero near the centre so pulled players do not jitter around the exact centre point.
	 */
	static ANF_BossGravityWell* SpawnWell(AActor* AuthorityActor, const FVector& Center, float Radius,
		float PullStrength, float Duration, float CenterDeadZoneRatio);

	/** Server only. Removes the pull on every machine and destroys the actor shortly after. */
	void StopWell();

	FVector GetWellCenter() const { return FVector(Center); }
	float GetWellRadius() const { return Radius; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void OnRep_Active();

	void RefreshTargets();
	bool ShouldAffect(const ACharacter* Character) const;
	void ApplyTo(ACharacter* Character, float Elapsed);
	void RemoveFrom(ACharacter* Character) const;
	void RemoveAll();
	/** Seconds since the server started the well; negative when the shared server clock is not available yet. */
	float GetElapsed() const;
	void EnsureFalloffCurve();

	UPROPERTY(ReplicatedUsing = OnRep_Active)
	bool bActive = false;

	UPROPERTY(Replicated)
	FVector_NetQuantize Center = FVector::ZeroVector;

	UPROPERTY(Replicated)
	float Radius = 800.0f;

	UPROPERTY(Replicated)
	float PullStrength = 450.0f;

	UPROPERTY(Replicated)
	float Duration = 3.0f;

	UPROPERTY(Replicated)
	float CenterDeadZoneRatio = 0.1f;

	UPROPERTY(Replicated)
	double StartServerTime = 0.0;

	UPROPERTY(Replicated)
	FName MotionName;

	/** Default subobject (stable network name) so root motion corrections can reference the same curve. */
	UPROPERTY()
	TObjectPtr<UCurveFloat> FalloffCurve;

	TArray<TWeakObjectPtr<ACharacter>> Affected;
	bool bFalloffBuilt = false;
};
