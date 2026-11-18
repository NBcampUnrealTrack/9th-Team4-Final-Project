#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NF_BossLoopingNiagara.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

/**
 * Cosmetic-only relay for a Niagara effect whose lifetime the server controls.
 * The server spawns it and later destroys it; every client plays the system while the actor exists and
 * removes it immediately when the actor is destroyed. Use for effects tied to a damage window (e.g. ground zones).
 */
UCLASS(NotBlueprintable, Transient)
class PROJECT_NF_API ANF_BossLoopingNiagara : public AActor
{
	GENERATED_BODY()

public:
	ANF_BossLoopingNiagara();

	/** Server only. Destroy the returned actor (or call StopEffect) to remove the effect on every client.
	 * RadiusParameterName (optional) receives Radius as a Niagara float user parameter, e.g. "User.Radius". */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Boss|VFX",
		meta = (DisplayName = "Spawn Controlled Boss Niagara"))
	static ANF_BossLoopingNiagara* SpawnEffect(AActor* AuthorityActor, UNiagaraSystem* System, FVector Location,
		FRotator Rotation, FVector Scale, FName RadiusParameterName, float Radius, float PlayRate = 1.0f);

	/** Server only. Removes the effect on every client. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Boss|VFX")
	void StopEffect();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void OnRep_System();
	void StartEffect();

	UPROPERTY(ReplicatedUsing = OnRep_System)
	TObjectPtr<UNiagaraSystem> NiagaraSystem;
	UPROPERTY(Replicated)
	FVector EffectScale = FVector::OneVector;
	UPROPERTY(Replicated)
	FName RadiusParameter;
	UPROPERTY(Replicated)
	float EffectRadius = 0.0f;
	/** Niagara custom time dilation (1 = authored speed). */
	UPROPERTY(Replicated)
	float EffectPlayRate = 1.0f;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SpawnedComponent;
};
