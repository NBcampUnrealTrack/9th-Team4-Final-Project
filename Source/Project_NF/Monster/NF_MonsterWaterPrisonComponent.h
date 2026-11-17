#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "NF_MonsterWaterPrisonComponent.generated.h"

class APlayerState;
class UNFGA_MonsterWaterPrison;
class UNF_MonsterAttributeSet;
class USphereComponent;

UENUM(BlueprintType)
enum class ENF_MonsterWaterPrisonPhase : uint8
{
	Available,
	Active,
	Resolved,
	Preparing
};

UENUM(BlueprintType)
enum class ENF_MonsterWaterPrisonResolveReason : uint8
{
	Unresolved,
	TimedOut,
	Broken
};

UCLASS(ClassGroup = (Monster), meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_MonsterWaterPrisonComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_MonsterWaterPrisonComponent();

	bool TryHandleDamage(UNF_MonsterAttributeSet& Attributes, float Damage,
		APlayerState* Attacker);

	bool ConsumeExplosionRequest();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|WaterPrison",
		meta = (ClampMin = "1.0"))
	float WaterPrisonMaxHealth = 200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|WaterPrison",
		meta = (ClampMin = "0.1", Units = "s"))
	float WaterPrisonDuration = 5.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|WaterPrison",
		meta = (ClampMin = "0.0", Units = "s"))
	float WaterPrisonPreparationDuration = 3.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|WaterPrison",
		meta = (ClampMin = "0.0", Units = "cm"))
	float WaterPrisonCollisionPadding = 20.0f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|WaterPrison")
	TSubclassOf<UNFGA_MonsterWaterPrison> ExplosionAbilityClass;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "NF|Monster|WaterPrison")
	float WaterPrisonHealth = 0.0f;

	UPROPERTY(ReplicatedUsing = OnRep_Phase, BlueprintReadOnly, Category = "NF|Monster|WaterPrison")
	ENF_MonsterWaterPrisonPhase Phase = ENF_MonsterWaterPrisonPhase::Available;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "NF|Monster|WaterPrison")
	ENF_MonsterWaterPrisonResolveReason ResolveReason = ENF_MonsterWaterPrisonResolveReason::Unresolved;

private:
	UFUNCTION()
	void OnRep_Phase();

	void ActivateWaterPrison();
	void HandleTimeout();
	void Resolve(APlayerState* Killer, bool bTimedOut);

	FTimerHandle WaterPrisonTimerHandle;
	UPROPERTY(Transient)
	TObjectPtr<USphereComponent> WaterPrisonCollision;

	TWeakObjectPtr<UNF_MonsterAttributeSet> ActiveAttributes;
	TWeakObjectPtr<APlayerState> InitialKiller;
	bool bExplosionRequested = false;
};
