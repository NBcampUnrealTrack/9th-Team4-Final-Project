#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "NF_MonsterWaterPrisonComponent.generated.h"

class UNFGA_MonsterWaterPrison;
class APlayerState;
class UPrimitiveComponent;
class USphereComponent;
class USoundBase;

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

	bool TryHandleDamage(float Damage, APlayerState* Attacker = nullptr);
	bool TryGetActiveHealth(float& OutHealth, float& OutMaxHealth) const;
	bool IsWaterPrisonCollision(const UPrimitiveComponent* Component) const;

	bool ShouldDeferCorpseRemoval() const;
	void StartAfterDeath();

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

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|WaterPrison|Audio")
	TSoftObjectPtr<USoundBase> WaterPrisonGenerateSound;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|WaterPrison|Audio")
	TSoftObjectPtr<USoundBase> WaterPrisonExplodeSound;

	UPROPERTY(ReplicatedUsing = OnRep_WaterPrisonHealth, BlueprintReadOnly, Category = "NF|Monster|WaterPrison")
	float WaterPrisonHealth = 0.0f;

	UPROPERTY(ReplicatedUsing = OnRep_Phase, BlueprintReadOnly, Category = "NF|Monster|WaterPrison")
	ENF_MonsterWaterPrisonPhase Phase = ENF_MonsterWaterPrisonPhase::Available;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "NF|Monster|WaterPrison")
	ENF_MonsterWaterPrisonResolveReason ResolveReason = ENF_MonsterWaterPrisonResolveReason::Unresolved;

private:
	UFUNCTION()
	void OnRep_Phase();

	UFUNCTION()
	void OnRep_WaterPrisonHealth();

	void ActivateWaterPrison();
	void HandleTimeout();
	void Resolve(bool bTimedOut);
	void StartShieldCollapse();

	FTimerHandle WaterPrisonTimerHandle;
	FTimerHandle ShieldCollapseTimerHandle;
	UPROPERTY(Transient)
	TObjectPtr<USphereComponent> WaterPrisonCollision;

	bool bExplosionRequested = false;
};
