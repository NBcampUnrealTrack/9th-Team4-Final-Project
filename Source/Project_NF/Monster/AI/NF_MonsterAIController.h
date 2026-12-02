#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "NF_MonsterAIController.generated.h"

class AActor;
class APawn;
class ANF_Monster;
class UAIPerceptionComponent;
class UAISenseConfig_Sight;
class UBehaviorTree;
class UGameplayEffect;

UCLASS()
class PROJECT_NF_API ANF_MonsterAIController : public AAIController
{
	GENERATED_BODY()
	
public:
	ANF_MonsterAIController();
	virtual FPathFollowingRequestResult MoveTo(const FAIMoveRequest& MoveRequest,
		FNavPathSharedPtr* OutPath = nullptr) override;
	void SetPendingPatrolDestination(const FVector& Destination);
	
	AActor* GetCurrentTargetActor() const;
	static bool IsValidPlayerTarget(const AActor* TargetActor);
	
	void ConsiderTargetActor(AActor* CandidateActor);

	/** Applies immediate combat awareness when a player damages this monster. */
	void ApplyDamageAggro(AActor* DamageSource);

	bool HasPersistentDamageAggro() const { return !DamageAggroLastHitTimes.IsEmpty(); }
	bool TryInheritDamageAggro(const ANF_MonsterAIController& Source);

	void SetGuardFocusActor(AActor* InGuardFocusActor);

	AActor* GetGuardFocusActor() const;
	
	void SetCurrentTargetActor(AActor* NewTargetActor);

	void ClearCurrentTargetActor(bool bForceClear = false);
	
	void UpdateLastKnownLocation();
	
protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|AI|Recovery")
	bool bRecoverFromStuckChase = true;

	// Instant GE: Health Add / Set By Caller / Data.Consumable.HealthRestore
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|AI|Recovery")
	TSubclassOf<UGameplayEffect> ReturnHealEffect;

	// 피격 어그로 만료로 귀환할 때 GAS MoveSpeed에 적용하는 배수
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|AI|Recovery",
		meta = (ClampMin = "1.0"))
	float ReturnMoveSpeedMultiplier = 2.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Monster|AI")
	TObjectPtr<UAIPerceptionComponent> MonsterPerceptionComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Monster|AI")
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|AI")
	TObjectPtr<UBehaviorTree> MonsterBehaviorTree;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|AI")
	FName TargetActorKeyName = TEXT("TargetActor");
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|AI")
	FName HasLineOfSightKeyName = TEXT("HasLineOfSight");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|AI")
	FName LastKnownLocationKeyName = TEXT("LastKnownLocation");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|AI")
	FName CombatSlotLocationKeyName = TEXT("CombatSlotLocation");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|AI")
	FName CombatSlotAnchorLocationKeyName = TEXT("CombatSlotAnchorLocation");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|AI")
	FName GuardFocusActorKeyName = TEXT("GuardFocusActor");
	
	// 타깃 변경 직후, 현재 타깃을 최소한 유지할 시간
	UPROPERTY(
		EditDefaultsOnly,
		BlueprintReadOnly,
		Category = "NF|Monster|AI|Targeting",
		meta = (ClampMin = "0.0", Units = "s"))
	float TargetLockDuration = 2.0f;

	// 잠금 시간이 끝난 뒤 새 후보가 이 거리만큼 더 가까울 때만 타깃을 바꾼다.
	UPROPERTY(
		EditDefaultsOnly,
		BlueprintReadOnly,
		Category = "NF|Monster|AI|Targeting",
		meta = (ClampMin = "0.0", Units = "cm"))
	float TargetSwitchDistanceMargin = 250.0f;

	// 같은 플레이어에게 마지막으로 피격된 시점부터 어그로를 유지하는 시간
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|AI|Targeting",
		meta = (ClampMin = "0.1", Units = "s"))
	float DamageAggroReleaseDelay = 6.0f;

	UFUNCTION()
	void HandleTargetPerceptionUpdated(
		AActor* UpdatedActor,
		FAIStimulus Stimulus);
	
private:
	void UpdateChaseRecovery();
	void UpdateTargetAvailability(const ANF_Monster& Monster);
	AActor* GetTrackedTargetActor() const;
	void StopTargetedCombat();
	void BeginReturnHome(bool bDamageAggroExpired = false);
	void FinishReturnHome(bool bTryTeleport);
	void ApplyReturnHeal(ANF_Monster& Monster) const;
	void UpdateDamageAggro(bool bAllowReturnHome = true);
	void SetDamageAggroTarget(AActor* TargetActor);

	FTimerHandle ChaseRecoveryTimer;
	FAIRequestID ChaseMoveId = FAIRequestID::InvalidRequest;
	FAIRequestID ReturnMoveId = FAIRequestID::InvalidRequest;
	TWeakObjectPtr<AActor> RecoveryTarget;
	FVector ChaseSampleLocation = FVector::ZeroVector;
	FVector ReturnSampleLocation = FVector::ZeroVector;
	float ChaseSampleTime = 0.0f;
	float ReturnDeadline = 0.0f;
	bool bChaseBlocked = false;
	bool bRetriedChase = false;
	bool bReturningHome = false;

	void HandleSightGained(AActor* TargetActor);
	void HandleSightLost(AActor* TargetActor);
	void UpdatePatrolSight();
	bool CanSeePatrolTarget(const APawn& Monster, const AActor& Target,
		const FVector& EyesLocation, const FVector& SightDirection, float SightRadius) const;

	TOptional<FVector> PendingPatrolDestination;
	FAIRequestID PatrolMoveId = FAIRequestID::InvalidRequest;
	FTimerHandle PatrolSightTimer;
	TWeakObjectPtr<AActor> PatrolSightTarget;
	float LastPatrolYaw = 0.0f;

	bool ShouldSwitchTarget(AActor* CandidateActor) const;

	AActor* FindClosestPerceivedPlayer(
		AActor* ExcludedActor) const;

	// 서버 월드 시간 기준으로 타깃 변경이 다시 허용되는 시각
	float TargetLockEndTime = 0.0f;

	TMap<TWeakObjectPtr<AActor>, double> DamageAggroLastHitTimes;
	TWeakObjectPtr<AActor> PersistentAggroTarget;
	// 만료 순간 시야에 있던 공격자는 시야를 벗어나거나 다시 공격할 때까지 제외한다.
	TSet<TWeakObjectPtr<AActor>> SuppressedSightTargets;
	TSet<TWeakObjectPtr<AActor>> UnavailableSightTargets;
};
