#pragma once

#include "CoreMinimal.h"
#include "NF_SkillVisualSettings.generated.h"

class ANF_SkillVisualActor;
class UCurveFloat;

// 피해/충돌 실행과 독립적인 액티브 스킬 연출 설정.
USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_SkillVisualSettings
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSubclassOf<ANF_SkillVisualActor> VisualActorClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bAttachToAvatar = true;
	// 비우면 캐릭터 Mesh, 없으면 액터 루트에 부착한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "bAttachToAvatar"))
	FName MeshName = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "bAttachToAvatar"))
	FName SocketName = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FVector LocationOffset = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FRotator RotationOffset = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FVector Scale = FVector::OneVector;
	// Instant 스킬은 GA 종료 후에도 이 시간만큼 연출을 유지한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.05", Units = "s"))
	float InstantDuration = 1.f;
	// 생성 중단 후 남은 파티클이 소멸할 여유 시간. 파티클 최대 수명 이상으로 설정한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.1", Units = "s"))
	float CleanupDelay = 3.f;

	// X: 차징 시작 후 초, Y: 조준을 포함한 기본 FOV에 더할 각도. 음수는 줌인.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ToolTip = "X = elapsed seconds, Y = FOV offset in degrees. Negative zooms in. None disables charge zoom."))
	TObjectPtr<UCurveFloat> ChargeFOVCurve;
	// 시전 몽타주 시작 시 적용한다. 몽타주가 없으면 실제 스킬 실행 시 시작한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ToolTip = "X = elapsed seconds, Y = FOV offset in degrees. Starts with the cast montage, or skill execution if no montage. Last key ends the curve."))
	TObjectPtr<UCurveFloat> CastFOVCurve;
	// 커브 종료 또는 시전 취소 시 기본 시야각으로 복귀하는 시간.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0", Units = "s"))
	float FOVReturnDuration = 0.2f;
	bool IsValid() const;
};
