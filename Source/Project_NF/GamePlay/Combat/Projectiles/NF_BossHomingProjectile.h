#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "NF_BossHomingProjectile.generated.h"

class ANF_Player;
class UAudioComponent;
class UStaticMeshComponent;
class UNiagaraSystem;
class USoundAttenuation;
class USoundBase;

/** Server-driven projectile that tracks the target player in 3D and faces its movement direction. */
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_BossHomingProjectile : public AActor
{
	GENERATED_BODY()
public:
	ANF_BossHomingProjectile();
	void InitializeProjectile(ANF_Player* Target, float Speed, float TriggerRadius, float BlastRadius,
		float LaunchVelocity, const FGameplayEffectSpecHandle& Damage, const FGameplayEffectSpecHandle& Airborne);
	static FVector CalculateTrackingLocation(const FVector& Current, const FVector& Target, float Speed, float DeltaSeconds);
	static constexpr float TrackingLifetime = 4.0f;
	/** Call before FinishSpawning. Seconds of tracking before the missile explodes in place. <= 0 keeps TrackingLifetime. */
	void SetTrackingLifetime(float Seconds) { LifetimeSeconds = Seconds > 0.f ? Seconds : TrackingLifetime; }
	virtual void Tick(float DeltaSeconds) override;
protected:
	/** Server event: use Spawn Replicated Boss Niagara for custom BP effects. Actor is destroyed after this callback. */
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|BossProjectile|VFX")
	void OnHomingExplosion(FVector ExplosionLocation, float BlastRadius);
	/** Optional automatic one-shot effect, independent of projectile destruction. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|VFX")
	TObjectPtr<UNiagaraSystem> ExplosionNiagaraSystem;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|VFX")
	FVector ExplosionNiagaraScale = FVector::OneVector;
	/** Also execute the shared ground impact cue (GameplayCue.Boss.ProjectileImpact) on explosion.
	 * Turn off when ExplosionNiagaraSystem already covers the visual (e.g. projectiles that burst mid-air). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|VFX")
	bool bExecuteGroundImpactCue = true;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	/** true = explode on touching world geometry (walls, floor, blocking volumes) instead of passing through. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile")
	bool bExplodeOnWorldHit = false;

	/** Sphere radius used for the world-geometry check. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile", meta = (ClampMin = "1.0", Units = "cm", EditCondition = "bExplodeOnWorldHit"))
	float WorldCollisionRadius = 40.f;

	/** Server only: where the missile moves this frame. Default flies straight at the target at MoveSpeed. */
	virtual FVector CalculateNextLocation(const FVector& Start, float DeltaSeconds);
	/** The target while it is alive, else null. */
	ANF_Player* GetLivingTarget() const;
	float GetMoveSpeed() const { return MoveSpeed; }
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|BossProjectile")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Flight loop audio, attached to the missile. Started locally on every client in BeginPlay (never on a
	 * dedicated server) and removed together with the actor, so it follows the missile and stops when it explodes. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|BossProjectile|Sound")
	TObjectPtr<UAudioComponent> FlightAudio;

	/** Looping sound while the missile flies. Empty = silent flight. Use a looping SoundWave/Cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|Sound")
	TObjectPtr<USoundBase> FlightLoopSound;

	/** 3D falloff for the flight loop. Empty uses the sound asset's own attenuation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|Sound")
	TObjectPtr<USoundAttenuation> FlightAttenuation;

	/** Multiplied by the player's SFX and master volume settings. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|Sound", meta = (ClampMin = "0.0"))
	float FlightVolume = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|Sound", meta = (ClampMin = "0.01"))
	float FlightPitch = 1.0f;

	/** Executed on every client when the missile explodes, at the explosion point.
	 * GC_Boss_HomingVolley_Explode plays the sound by overriding Play Cue Sound. Empty tag = no cue.
	 * (The shared GameplayCue.Boss.ProjectileImpact cue still runs as before.) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BossProjectile|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag ExplodeCueTag;
private:
	void Explode();
	bool IsLivingPlayer(ANF_Player* Player) const;
	TWeakObjectPtr<ANF_Player> TargetPlayer;
	UPROPERTY(Transient)
	FGameplayEffectSpecHandle DamageSpec;
	UPROPERTY(Transient)
	FGameplayEffectSpecHandle AirborneSpec;
	float MoveSpeed = 600.f;
	float DetectionRadius = 120.f;
	float ExplosionRadius = 300.f;
	float AirborneLaunchVelocity = 650.f;
	float LifetimeSeconds = TrackingLifetime;
	bool bExploded = false;
	FTimerHandle LifetimeTimer;
};
