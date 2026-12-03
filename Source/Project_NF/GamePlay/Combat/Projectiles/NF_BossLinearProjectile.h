#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayEffectTypes.h"
#include "NF_BossLinearProjectile.generated.h"

class ANF_Player;
class USceneComponent;
class UStaticMeshComponent;
class UNiagaraSystem;

/**
 * Straight-line boss projectile at constant speed. The server sweeps its path for living players, applies
 * DamageSpec once per player and is destroyed on a player hit, a wall hit or after MaxDistance.
 * Clients move it locally from the replicated velocity (no movement replication), so it stays smooth.
 */
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_BossLinearProjectile : public AActor
{
	GENERATED_BODY()

public:
	ANF_BossLinearProjectile();

	/** Call between SpawnActorDeferred and FinishSpawning (server only). Direction is flattened by the caller. */
	void InitializeProjectile(const FVector& InDirection, float InSpeed, float InMaxDistance, float InHitRadius,
		const FGameplayEffectSpecHandle& InDamageSpec);

	/** Optional, between SpawnActorDeferred and FinishSpawning (server only): keep HeightAboveGround over the
	 * floor below while flying, climbing steps up to MaxStepHeight (stairs, a pit edge) and dropping down ledges.
	 * Taller obstacles still stop it when bStopOnWorldStatic. Intended for flat (horizontal) shots. */
	void EnableGroundFollow(float HeightAboveGround, float MaxStepHeight);

	/** Optional, between SpawnActorDeferred and FinishSpawning (server only): fly straight until a living player comes
	 * within TriggerRadius (in front of the projectile), then turn horizontally toward that player at TurnRateDegPerSec.
	 * The lock is released when the player leaves the radius or has been hit. Speed stays constant. */
	void EnableProximityHoming(float TriggerRadius, float TurnRateDegPerSec);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server event when a player is hit (before destruction when bDestroyOnPlayerHit). Use Spawn Replicated Boss Niagara. */
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|BossProjectile|VFX")
	void OnLinearProjectileHit(ANF_Player* HitPlayer, FVector HitLocation);

	/** Optional one-shot effect at a player or wall hit (not when the projectile simply runs out of range). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|VFX")
	TObjectPtr<UNiagaraSystem> HitNiagaraSystem;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|VFX")
	FVector HitNiagaraScale = FVector::OneVector;

	/** false = pierce: keeps flying and can hit every player on its path once. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile")
	bool bDestroyOnPlayerHit = true;

	/** Stop at walls/props (WorldStatic). The check is a line at the projectile centre, so the floor does not stop it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile")
	bool bStopOnWorldStatic = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|BossProjectile")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|BossProjectile")
	TObjectPtr<UStaticMeshComponent> Mesh;

private:
	void ServerStep(float DeltaSeconds);
	void HitPlayer(ANF_Player* Player, const FVector& HitLocation);
	void FinishProjectile(bool bPlayHitEffect);
	static bool IsLivingPlayer(const ANF_Player* Player);
	/** Server picks/releases HomingTarget; server and clients both steer Velocity toward it. */
	void UpdateHoming(float DeltaSeconds);
	/** Ground-follow height at the step end (horizontal XY of End). Returns End unchanged when not following. */
	FVector FollowGround(const FVector& Start, const FVector& End) const;

	UPROPERTY(Replicated)
	FVector_NetQuantize100 Velocity = FVector::ZeroVector;

	/** Replicated (initial only) so clients follow the same floor cosmetically. */
	UPROPERTY(Replicated)
	bool bFollowGround = false;

	UPROPERTY(Replicated)
	float GroundHeight = 60.0f;

	UPROPERTY(Replicated)
	float GroundMaxStepHeight = 600.0f;

	/** <= 0 = no proximity homing. Replicated (initial only). */
	UPROPERTY(Replicated)
	float HomingTriggerRadius = 0.0f;

	UPROPERTY(Replicated)
	float HomingTurnRate = 360.0f;

	/** Player the projectile currently turns toward (server decides; clients steer the same way cosmetically). */
	UPROPERTY(Replicated)
	TObjectPtr<ANF_Player> HomingTarget;

	UPROPERTY(Transient)
	FGameplayEffectSpecHandle DamageSpec;

	TSet<TWeakObjectPtr<ANF_Player>> HitPlayers;
	float MaxDistance = 2500.0f;
	float HitRadius = 60.0f;
	float TravelledDistance = 0.0f;
	bool bFinished = false;
};
