#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "NF_MonsterWaterPrisonComponent.generated.h"

class APlayerState;
class UNF_MonsterAttributeSet;

UENUM(BlueprintType)
enum class ENF_MonsterWaterPrisonPhase : uint8
{
	Available,
	Active,
	Resolved
};

UCLASS(ClassGroup = (Monster), meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_MonsterWaterPrisonComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_MonsterWaterPrisonComponent();

	bool TryHandleDamage(UNF_MonsterAttributeSet& Attributes, float Damage,
		APlayerState* Attacker);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|WaterPrison",
		meta = (ClampMin = "1.0"))
	float WaterPrisonMaxHealth = 60.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|WaterPrison",
		meta = (ClampMin = "0.1", Units = "s"))
	float WaterPrisonDuration = 5.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "NF|Monster|WaterPrison")
	float WaterPrisonHealth = 0.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "NF|Monster|WaterPrison")
	ENF_MonsterWaterPrisonPhase Phase = ENF_MonsterWaterPrisonPhase::Available;

private:
	void HandleTimeout();
	void Resolve(APlayerState* Killer, bool bTimedOut);

	FTimerHandle WaterPrisonTimerHandle;
	TWeakObjectPtr<UNF_MonsterAttributeSet> ActiveAttributes;
	TWeakObjectPtr<APlayerState> InitialKiller;
};
