#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NF_BossNiagaraBurst.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

/** One-shot cosmetic relay independent of the missile/GA lifetime. Non-looping systems end by themselves;
 * looping systems need a Duration > 0, otherwise they never stop. */
UCLASS(NotBlueprintable, Transient)
class PROJECT_NF_API ANF_BossNiagaraBurst : public AActor
{
	GENERATED_BODY()
public:
	ANF_BossNiagaraBurst();
	/** Call on the server from a GA/projectile BP event. Each relevant client plays the system locally.
	 * PlayRate scales the effect's simulation speed (Niagara custom time dilation, 1 = normal).
	 * Duration > 0 deactivates the effect after that many game seconds (spawning stops, live particles finish);
	 * 0 = play until the system completes by itself. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Boss|VFX", meta = (DisplayName = "Spawn Replicated Boss Niagara"))
	static ANF_BossNiagaraBurst* SpawnBurst(AActor* AuthorityActor, UNiagaraSystem* System,
		FVector Location, FRotator Rotation, FVector Scale, float PlayRate = 1.0f, float Duration = 0.0f);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
	UFUNCTION()
	void OnRep_System();
	void PlayBurst();
	void StopEffect();
	UPROPERTY(Replicated)
	float EffectDuration = 0.0f;
	TWeakObjectPtr<UNiagaraComponent> SpawnedComponent;
	FTimerHandle StopTimer;
	UPROPERTY(ReplicatedUsing = OnRep_System)
	TObjectPtr<UNiagaraSystem> NiagaraSystem;
	UPROPERTY(Replicated)
	FVector EffectScale = FVector::OneVector;
	UPROPERTY(Replicated)
	float EffectPlayRate = 1.0f;
	bool bPlayed = false;
};
