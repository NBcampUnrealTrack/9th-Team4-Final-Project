#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayEffectTypes.h"
#include "NF_MeleeStunState.generated.h"
class ACharacter;
class AController;
class UAbilitySystemComponent;
class UGameplayEffect;

// One state actor per victim, so overlapping melee stuns do not restore movement early.
UCLASS(NotBlueprintable, Transient)
class PROJECT_NF_API ANF_MeleeStunState : public AActor
{
 GENERATED_BODY()
public:
 ANF_MeleeStunState();
 static bool Apply(AActor* Source, ACharacter* Victim, TSubclassOf<UGameplayEffect> Effect, float Duration);
 virtual void Tick(float DeltaSeconds) override;
 virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
 virtual void EndPlay(EEndPlayReason::Type Reason) override;
private:
 UFUNCTION() void OnRep_Victim();
 UPROPERTY(ReplicatedUsing=OnRep_Victim) TObjectPtr<ACharacter> Victim;
 TWeakObjectPtr<AController> LockedController;
 TWeakObjectPtr<UAbilitySystemComponent> TargetASC;
 TArray<FActiveGameplayEffectHandle> Effects;
 double EndsAt = 0;
 uint8 PreviousMode = 0;
 uint8 PreviousCustomMode = 0;
 bool bMovementLocked = false;
};
