#pragma once

#include "CoreMinimal.h"
#include "Component/MotionMatchingCharacterMovementComponent.h"
#include "NF_CharacterMovementComponent.generated.h"

// MotionMatching 이동에 스킬 이동 제한, 공중 점프 속도와 JumpOff 동작을 추가한다.
UCLASS()
class PROJECT_NF_API UNF_CharacterMovementComponent : public UMotionMatchingCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UNF_CharacterMovementComponent();
	virtual bool DoJump(bool bReplayingMoves, float DeltaTime) override;
	// Supplied on server and clients by the skill's replicated jump bridge. 0 uses normal jump speed.
	void SetSkillAirJumpZVelocity(float Value) { SkillAirJumpZVelocity = FMath::IsFinite(Value) ? FMath::Max(0.f, Value) : 0.f; }
	float GetSkillAirJumpZVelocity() const { return SkillAirJumpZVelocity; }

	virtual void JumpOff(AActor* MovementBaseActor) override;
	virtual FVector GetBestDirectionOffActor(AActor* BaseActor) const override;
	// Used by pawn input and movement prediction/server replay. Gravity and launches stay enabled.
	bool IsSkillMovementBlocked() const;
	virtual FVector ConstrainInputAcceleration(const FVector& InputAcceleration) const override;
	virtual float GetMaxAcceleration() const override;
	
	// 기절(State_Life_Downed) 중에는 질주·걷기 계산 대신 기어가기 속도를 돌려줌
	virtual float GetMaxSpeed() const override;
	
	// 기절(State_Life_Downed) 중에는 점프 시도를 거부
	virtual bool CanAttemptJump() const override;
	
	// 기절 중 기어가기 최대 속도. 플레이어 데이터 에셋 값을 NF_Player::ConfigData에서 넣어 줌 (서버·클라 모두)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF_Movement|Downed")
	float DownedCrawlSpeed = 100.0f;

protected:
	// 옆으로 밀리는 최대 속도 = 최대 속도 × 이 값 (엔진 기본 0.85)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF_Movement|JumpOff", meta = (ClampMin = "0.0"))
	float JumpOffHorizontalSpeedScale = 0.3f;

private:
	float SkillAirJumpZVelocity = 0.f;
};
