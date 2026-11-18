#pragma once

#include "CoreMinimal.h"
#include "NF_SkillVisualSettings.generated.h"

class ANF_SkillVisualActor;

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
	bool IsValid() const;
};
