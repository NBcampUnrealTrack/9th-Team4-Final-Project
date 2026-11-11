#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayEffectTypes.h"
#include "NF_AirStrike.generated.h"

class USceneComponent;
class UNF_AreaIndicatorComponent;
class ANF_AirStrikeBomb;

/** @Owner: 스킬 담당 (구현: Codex) | 2026-10-13
 * 목적: 서버가 일정 시간 동안 범위 내 무작위 지점에 미사일을 연속 생성한다.
 */
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_AirStrike : public AActor
{
	GENERATED_BODY()
public:
	ANF_AirStrike();
	void InitializeStrike(FVector Center, FVector Direction, const FGameplayEffectSpecHandle& InDamageSpec);
	float GetStrikeRadius() const { return FMath::Max(StrikeRadius, 1.0f); }
	bool IsStrikeConfigured() const;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|AirStrike")
	TObjectPtr<USceneComponent> SceneRoot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|AirStrike")
	TObjectPtr<UNF_AreaIndicatorComponent> WarningArea;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|AirStrike", meta = (ClampMin = "1.0", Units = "cm"))
	float StrikeRadius = 1000.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|AirStrike", meta = (ClampMin = "0.0", Units = "s"))
	float WarningDelay = 1.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|AirStrike", meta = (ClampMin = "100.0", Units = "cm"))
	float SpawnHeight = 2200.0f;
	/** 장애물에 먼저 충돌하지 않았을 때 생성부터 지면 도착까지 걸리는 시간. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|AirStrike", meta = (ClampMin = "0.1", Units = "s"))
	float FallDuration = 0.6f;
	/** 첫 생성부터 연속 공습이 유지되는 시간. 종료 시점에는 새 미사일을 생성하지 않는다. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|AirStrike", meta = (ClampMin = "0.1", Units = "s"))
	float StrikeDuration = 3.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|AirStrike", meta = (ClampMin = "0.01", Units = "s"))
	float SpawnInterval = 0.15f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|AirStrike", meta = (ClampMin = "1", ClampMax = "128"))
	int32 MissilesPerWave = 1;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|AirStrike")
	TSubclassOf<ANF_AirStrikeBomb> BombClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|AirStrike", meta = (ClampMin = "100.0", Units = "cm"))
	float GroundSearchDepth = 5000.0f;

private:
	void StartStrike();
	void SpawnWave();
	void DropBomb(FVector Target);
	UFUNCTION()
	void RefreshVisuals();
	UPROPERTY(ReplicatedUsing = RefreshVisuals)
	FVector StrikeCenter = FVector::ZeroVector;
	UPROPERTY(ReplicatedUsing = RefreshVisuals)
	float ReplicatedRadius = 1000.0f;
	UPROPERTY(Transient)
	FGameplayEffectSpecHandle DamageSpec;
	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<ANF_AirStrikeBomb>> DroppedBombs;

	FTimerHandle StartTimer;
	FTimerHandle WaveTimer;
	double StrikeEndTime = 0.0;
};
