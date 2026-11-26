#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayEffectTypes.h"
#include "NF_OnHitDamageZone.generated.h"

class UAbilitySystemComponent;
class UGameplayEffect;
class UNF_AreaDamageComponent;
class UNiagaraComponent;

// 명중 위치에 고정되는 장판. 서버에서 주기 피해, 각 클라이언트에서 Niagara를 재생한다.
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_OnHitDamageZone : public AActor
{
	GENERATED_BODY()

public:
	ANF_OnHitDamageZone();
	// Deferred Spawn 후 FinishSpawning 전에 호출한다. GA가 해제돼도 생성된 장판은 수명까지 유지한다.
	void InitializeZone(AActor* Avatar, UAbilitySystemComponent* SourceASC, float AbilityLevel);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Components")
	TObjectPtr<UNF_AreaDamageComponent> AreaDamage;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Components")
	TObjectPtr<UNiagaraComponent> Niagara;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|On Hit Damage Zone", meta = (ClampMin = "1.0", Units = "cm"))
	float Radius = 300.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|On Hit Damage Zone", meta = (ClampMin = "0.1", Units = "s"))
	float Duration = 5.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|On Hit Damage Zone", meta = (ClampMin = "0.1", Units = "s"))
	float DamageInterval = 1.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|On Hit Damage Zone", meta = (ClampMin = "0.0"))
	float DamagePerTick = 10.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|On Hit Damage Zone")
	bool bRequireLineOfSight = true;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|On Hit Damage Zone")
	TSubclassOf<UGameplayEffect> DamageEffectClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|On Hit Damage Zone|Debug")
	bool bEnableDebugLogs = true;

private:
	void ApplyDamageTick();
	UFUNCTION() bool IsEnemyTarget(AActor* Target);

	UPROPERTY(Replicated) TObjectPtr<AActor> SourceAvatar;
	UPROPERTY(Transient) FGameplayEffectSpecHandle DamageSpec;
	TWeakObjectPtr<UAbilitySystemComponent> SourceAbilitySystem;
	FTimerHandle DamageTimer;

	float SourceAbilityLevel = 1.f;
	double EndTime = 0.0;
	bool bEnding = false;
};
