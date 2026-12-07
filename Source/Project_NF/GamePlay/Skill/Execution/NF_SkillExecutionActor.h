#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/NetSerialization.h"
#include "GameplayEffectTypes.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "GamePlay/Skill/Execution/Deployment/NF_DeployableComponent.h"
#include "GamePlay/Skill/Execution/Effects/NF_RepeatApplicationComponent.h"
#include "GamePlay/Skill/Preview/NF_SkillPreviewData.h"
#include "NF_SkillExecutionActor.generated.h"

class UNFGA_SkillBase;
class UGameplayEffect;
class UPrimitiveComponent;
class UCharacterMovementComponent;
class ACharacter;
class AController;

USTRUCT()
struct FNF_SkillExecutionFrame
{
	GENERATED_BODY()
	UPROPERTY()
	bool bActive = false;
	UPROPERTY()
	bool bHasTarget = false;
	// 단발 빔은 서버에서 확정한 발사 위치를 잔상 수명 동안 유지한다.
	UPROPERTY()
	bool bBeamAimLocked = false;
	UPROPERTY()
	bool bSingleShotBeam = false;
	UPROPERTY()
	FVector Start = FVector::ZeroVector;
	UPROPERTY()
	FVector End = FVector::ZeroVector;
	// 데칼 표시용 충돌 정보. 위치는 End를 사용한다.
	UPROPERTY()
	bool bBeamSurfaceHit = false;
	UPROPERTY()
	FVector BeamImpactNormal = FVector::ZeroVector;
	UPROPERTY()
	TObjectPtr<AActor> BeamHitActor;
	UPROPERTY()
	TObjectPtr<UPrimitiveComponent> BeamHitComponent;
	UPROPERTY()
	FName BeamImpactBone;
	UPROPERTY()
	float DisplayRadius = 0.0f;
	UPROPERTY()
	bool bCosmeticOnly = false;
	UPROPERTY()
	bool bShowCosmeticRadius = false;
	UPROPERTY()
	float CosmeticDuration = 0.0f;
};
DECLARE_MULTICAST_DELEGATE(FNF_SkillExecutionEnded);

// @Owner: 스킬 담당 (구현: Codex) | 2026-10-14
// 목적: BP에 부착한 타기팅/반복/피해/설치/체력 컴포넌트를 그래프 없이 연결한다.
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_SkillExecutionActor : public AActor
{
	GENERATED_BODY()
public:
	ANF_SkillExecutionActor();
	void InitializeExecution(AActor* Avatar, UNFGA_SkillBase* Ability);
	bool ValidateComposition() const;
	bool PrepareExecution();
	bool CanRunIndependently() const;
	// Started projectiles and stationary deployments survive caster EMP; maintained beams/followers do not.
	bool SurvivesCasterEMP() const;
	bool HasProjectileLaunch() const;
	bool HasGroundTravel() const;
	bool GetProjectilePreviewData(AActor* Avatar, FNF_SkillPreviewData& Data) const;
	bool ValidateProjectileDirection(AActor* Avatar, FVector Direction) const;
	bool StartExecution();
	// EMP 등 GA가 직접 판정하는 스킬의 표시 전용 실행. 피해/타기팅 컴포넌트는 실행하지 않는다.
	bool StartCosmeticExecution(AActor* Avatar, float Duration, float Radius, bool bShowRadius);
	UFUNCTION(BlueprintPure, Category = "NF|Skill Execution|Visual")
	float GetDisplayRadius() const { return Frame.DisplayRadius; }
	void StopExecution();
	FNF_SkillExecutionEnded OnExecutionEnded;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Skill Execution|Damage")
	TObjectPtr<class UNF_SkillHitFeedbackComponent> SkillHitFeedback;
	virtual void BeginPlay() override;
	virtual void PostInitializeComponents() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	// 범위 피해 컴포넌트가 있을 때만 필요하다. 벽처럼 공격하지 않는 설치물은 비워둔다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill Execution|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill Execution|Damage")
	FGameplayTag DamageMagnitudeTag;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill Execution|Damage", meta = (ClampMin = "0.0"))
	float DamageMagnitude = 50.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill Execution")
	bool bFollowSource = false;
	// Beam executions can face the view without changing weapon zoom or player input state.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill Execution|Aim")
	bool bFaceViewWhileBeamActive = true;
	// Instant + BeamTargeting + 반복 컴포넌트 없음일 때의 발사 잔상 시간.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill Execution|Beam", meta = (ClampMin = "0.05", Units = "s"))
	float InstantBeamVisualDuration = 0.3f;
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Skill Execution")
	void ExecutionStarted();
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Skill Execution")
	void ExecutionStopped();
	UFUNCTION(BlueprintImplementableEvent, BlueprintCosmetic, Category = "NF|Skill Execution")
	void DetonationCosmetic(FVector Location, float Radius);
private:
	friend class FNF_SingleShotBeamTest;
	void FinishInstantBeam();
	bool FireInstantBeam();
	FTimerHandle InstantBeamTimer;
	bool bSingleShotDamageApplied = false;
	bool bSingleShotImpactShown = false;
	friend class FNF_EMPTest;
	friend class FNF_GravityFieldTest;
	UFUNCTION()
	void HandleHitEffectsSubmitted(AActor* Target, int32 EffectCount);
	UFUNCTION()
	void HandleDetonated();
	UFUNCTION()
	void HandleGroundTravelEnded();
	UFUNCTION(NetMulticast, Reliable)
	void MulticastDetonation(FVector Location, float Radius);
	UFUNCTION()
	void ApplyAttack(int32 Index);
	UFUNCTION()
	void HandleRepeatStopped(ENF_RepeatStopReason Reason);
	UFUNCTION()
	void HandleDeploymentEnded(ENF_DeploymentEndReason Reason);
	UFUNCTION()
	void OnRep_Frame();
	bool UpdateTarget();
	void UpdateBeamSourceFacing();
	void ClearBeamFacingPrerequisite();
	void ReleaseBeamAimPose();
	void UpdateLocalBeamAim();
	bool AcceptBeamAim(FVector ViewLocation, FVector ViewDirection);
	UFUNCTION(Server, Unreliable)
	void ServerUpdateBeamAim(FVector_NetQuantize10 ViewLocation, FVector_NetQuantizeNormal ViewDirection);
	void UpdateVisuals();
	void NotifyCosmeticStarted();
	UPROPERTY(Replicated)
	TObjectPtr<AActor> SourceAvatar;
	UPROPERTY(ReplicatedUsing = OnRep_Frame)
	FNF_SkillExecutionFrame Frame;
	UPROPERTY(Transient)
	FGameplayEffectSpecHandle DamageSpec;
	TWeakObjectPtr<UNFGA_SkillBase> SourceAbility;
	TWeakObjectPtr<UCharacterMovementComponent> FacingMovement;
	TWeakObjectPtr<ACharacter> BeamAimCharacter;
	// 서버에만 보관하며 클라이언트에는 최종 Frame만 복제한다.
	TWeakObjectPtr<AController> BeamAimController;
	FVector BeamViewLocation = FVector::ZeroVector;
	FVector BeamViewDirection = FVector::ForwardVector;
	double NextBeamAimSendTime = 0.;
	double LastBeamAimReceiveTime = -1.;
	bool bHasBeamAim = false;
	FNF_SkillPreviewData PreviewData;
	FVector ConfirmedLaunchDirection = FVector::ForwardVector;
	bool bHasLaunchDirection = false;
	bool bGroundResolved = false;
	bool bStartedNotified = false;
	bool bStopping = false;
	bool bPrepared = false;
	bool bEndedNotified = false;
	bool bFacingDiagnosticLogged = false;
};
