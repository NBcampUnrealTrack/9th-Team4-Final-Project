#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NF_BossLineExplosionChain.generated.h"

class UNiagaraSystem;

/** Everything a client needs to play one line's explosion chain. Replicated once as a whole. */
USTRUCT()
struct FNF_BossLineChainParams
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UNiagaraSystem> System = nullptr;
	UPROPERTY() FVector_NetQuantize10 Start = FVector::ZeroVector;
	UPROPERTY() FVector_NetQuantize10 End = FVector::ZeroVector;
	UPROPERTY() float Spacing = 150.0f;
	UPROPERTY() float Interval = 0.02f;
	UPROPERTY() FVector Scale = FVector::OneVector;
	UPROPERTY() float ZOffset = 0.0f;
	UPROPERTY() bool bSnapToGround = true;
};

/**
 * Cosmetic-only relay: plays small non-looping Niagara bursts from Start to End, one after another.
 * Each client runs its own timer, so only one actor per line is replicated and the chain is independent of
 * the GA lifetime and of damage (damage is applied by the GA, never here).
 */
UCLASS(NotBlueprintable, Transient)
class PROJECT_NF_API ANF_BossLineExplosionChain : public AActor
{
	GENERATED_BODY()

public:
	ANF_BossLineExplosionChain();

	/** Server only. Spawns the relay; every relevant client (and a listen-server host) plays the chain. */
	static ANF_BossLineExplosionChain* SpawnChain(AActor* AuthorityActor, const FNF_BossLineChainParams& Params);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void OnRep_ChainParams();
	void StartChain();
	void PlayNext();
	int32 GetPointCount() const;

	UPROPERTY(ReplicatedUsing = OnRep_ChainParams)
	FNF_BossLineChainParams ChainParams;

	bool bStarted = false;
	int32 NextIndex = 0;
	int32 PointCount = 0;
	FTimerHandle ChainTimer;
};
