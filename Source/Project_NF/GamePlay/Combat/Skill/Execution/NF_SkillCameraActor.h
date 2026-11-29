#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GamePlay/Combat/Skill/Data/NF_SkillVisualSettings.h"
#include "NF_SkillCameraActor.generated.h"

class APawn;
class UCurveFloat;
class UNF_SkillCameraModifier;
class APlayerCameraManager;

// 한 구조체로 전달하여 차징→시전 전환과 커브/시각 정보가 함께 적용된다.
USTRUCT()
struct FNF_SkillCameraState
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<APawn> Avatar;
	UPROPERTY() TObjectPtr<UCurveFloat> Curve;
	UPROPERTY() double StartedAt = 0.;
	UPROPERTY() float Duration = 0.f;
	UPROPERTY() float ReturnDuration = 0.2f;
	UPROPERTY() int32 Revision = 0;
	UPROPERTY() uint8 Phase = 0; // 0: 차징, 1: 시전, 2: 복귀.
	UPROPERTY() bool bSynchronizedTime = false;
};

// 서버 GA의 카메라 연출 정보만 소유 클라이언트에 전달한다.
UCLASS(NotBlueprintable, Transient)
class PROJECT_NF_API ANF_SkillCameraActor : public AActor
{
	GENERATED_BODY()
public:
	ANF_SkillCameraActor();
	static ANF_SkillCameraActor* SpawnForSkill(AActor* Avatar, const FNF_SkillVisualSettings& Settings,
		bool bCharge, float ChargeDuration);
	void StartCast();
	void StopCharge();
	void StopCamera();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void SetPhase(UCurveFloat* Curve, float Duration, uint8 Phase);
	void ApplyLocalState();
	void ReleaseModifier();
	UPROPERTY(Replicated) FNF_SkillCameraState CameraState;
	UPROPERTY(Transient) FNF_SkillVisualSettings Settings;
	UPROPERTY(Transient) TObjectPtr<UNF_SkillCameraModifier> Modifier;
	TWeakObjectPtr<APlayerCameraManager> LocalCamera;
	int32 AppliedRevision = 0;
};
