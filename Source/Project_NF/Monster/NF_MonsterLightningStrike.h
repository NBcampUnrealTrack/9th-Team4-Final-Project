#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Templates/SharedPointer.h"
#include "TimerManager.h"
#include "NF_MonsterLightningStrike.generated.h"

class ANF_Monster;
class UAbilitySystemComponent;
class UGameplayEffect;
class UNiagaraSystem;
class UNiagaraComponent;

// @Owner: 경환 | 2026-11-18
UCLASS()
class PROJECT_NF_API ANF_MonsterLightningStrike : public AActor
{
	GENERATED_BODY()
public:
	using FDamageTargets = TSet<TWeakObjectPtr<UAbilitySystemComponent>>;

	ANF_MonsterLightningStrike();
	void InitializeStrike(float InDelay, float InRadius, float InMultiplier,
		TSubclassOf<UGameplayEffect> InDamageEffect, const TSharedRef<FDamageTargets>& InDamagedTargets);
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Lightning")
	TObjectPtr<UNiagaraSystem> WarningVfx;
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Lightning")
	TObjectPtr<UNiagaraSystem> StrikeVfx;
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Lightning")
	FVector VfxScale = FVector(1.0f);
private:
	void Strike();
	void ClearStrikeVfx();
	UFUNCTION()
	void OnRep_Struck();
	UPROPERTY(ReplicatedUsing = OnRep_Struck)
	bool bStruck = false;
	bool bStrikeVisualPlayed = false;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> WarningComponent;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> StrikeComponent;
	UPROPERTY(Transient)
	TSubclassOf<UGameplayEffect> DamageEffect;
	TSharedPtr<FDamageTargets> DamagedTargets;
	float StrikeDelay = 0.7f;
	float DamageRadius = 180.0f;
	float DamageMultiplier = 1.5f;
	FTimerHandle StrikeTimer;
	FTimerHandle StrikeVfxTimer;
};
