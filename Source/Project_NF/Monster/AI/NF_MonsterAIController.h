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
	
	void ConsiderTargetActor(AActor* CandidateActor);

	/** Applies immediate combat awareness when a player damages this monster. */
	void ApplyDamageAggro(AActor* DamageSource);

	bool HasPersistentDamageAggro() const { return bPersistentDamageAggro; }
	void UpdateDamageAggro();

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

	// 0이면 피격 어그로의 거리 기반 해제를 사용하지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|AI|Targeting",
		meta = (ClampMin = "0.0", Units = "cm"))
	float DamageAggroReleaseDistance = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|AI|Targeting",
		meta = (ClampMin = "0.0", Units = "s"))
	float DamageAggroReleaseDelay = 4.0f;

	UFUNCTION()
	void HandleTargetPerceptionUpdated(
		AActor* UpdatedActor,
		FAIStimulus Stimulus);
	
private:
	void UpdateChaseRecovery();
	void BeginReturnHome();
	void FinishReturnHome(bool bTryTeleport);
	void ApplyReturnHeal(ANF_Monster& Monster) const;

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

	bool IsValidPlayerTarget(const AActor* TargetActor) const;

	bool ShouldSwitchTarget(AActor* CandidateActor) const;

	AActor* FindClosestPerceivedPlayer(
		AActor* ExcludedActor) const;

	// 서버 월드 시간 기준으로 타깃 변경이 다시 허용되는 시각
	float TargetLockEndTime = 0.0f;

	// A player that damages the monster remains its target until force-cleared.
	bool bPersistentDamageAggro = false;
	float LastDamageAggroTime = 0.0f;

	TWeakObjectPtr<AActor> PersistentAggroTarget;
};
