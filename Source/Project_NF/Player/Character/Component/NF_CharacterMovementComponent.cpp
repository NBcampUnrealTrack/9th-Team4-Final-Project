#include "NF_CharacterMovementComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Character.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Skill.h"


UNF_CharacterMovementComponent::UNF_CharacterMovementComponent()
{
	// 위로 띄우는 세기 = JumpZVelocity × 이 값 (엔진 기본 0.5)
	JumpOffJumpZFactor = 0.2f;
}

bool UNF_CharacterMovementComponent::DoJump(bool bReplayingMoves, float DeltaTime)
{
	// Holding the first jump also calls DoJump after JumpCurrentCount becomes 1.
	// Do not turn that hold into a second-jump boost. Walking off a ledge consumes count 1 as well.
	const bool bAirJump = CharacterOwner && (CharacterOwner->bWasJumping
		? CharacterOwner->JumpCurrentCount >= 2 : CharacterOwner->JumpCurrentCount >= 1);
	if (!bAirJump || SkillAirJumpZVelocity <= 0.f) { return Super::DoJump(bReplayingMoves, DeltaTime); }
	const bool bStartingJump = !CharacterOwner->bWasJumping;
	const float AirSpeed = SkillAirJumpZVelocity;
	TGuardValue<float> JumpSpeedGuard(JumpZVelocity, AirSpeed);
	const bool bJumped = Super::DoJump(bReplayingMoves, DeltaTime);
	if (bJumped && bStartingJump)
	{
		// A lower configured second jump must not retain the first jump's faster upward velocity.
		if (HasCustomGravity()) { SetGravitySpaceZ(Velocity, AirSpeed); }
		else { Velocity.Z = AirSpeed; }
	}
	return bJumped;
}

bool UNF_CharacterMovementComponent::IsSkillMovementBlocked() const
{
	const auto* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	return IsValid(ASC) && ASC->HasMatchingGameplayTag(NFTag_Skill::State_Skill_BlockMovement);
}

FVector UNF_CharacterMovementComponent::ConstrainInputAcceleration(const FVector& InputAcceleration) const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	if (IsValid(ASC) == true)
	{
		if (ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead) == true) return FVector::ZeroVector;
	}
	
	// Reject queued local input and acceleration received in client movement packets.
	return IsSkillMovementBlocked() ? FVector::ZeroVector : Super::ConstrainInputAcceleration(InputAcceleration);
}

float UNF_CharacterMovementComponent::GetMaxAcceleration() const
{
	return IsSkillMovementBlocked() ? 0.f : Super::GetMaxAcceleration();
}


// 엔진 JumpOff와 같은 흐름(재진입 방지, 커스텀 중력 처리 포함). 옆으로 밀리는 배율만 JumpOffHorizontalSpeedScale로 바꿈
void UNF_CharacterMovementComponent::JumpOff(AActor* MovementBaseActor)
{
	if (bPerformingJumpOff == true) return;
	if (IsValid(CharacterOwner) == false) return;

	bPerformingJumpOff = true;

	const float HorizontalMaxSpeed = GetMaxSpeed() * JumpOffHorizontalSpeedScale;
	Velocity += GetBestDirectionOffActor(MovementBaseActor) * HorizontalMaxSpeed;

	if (ProjectToGravityFloor(Velocity).Size() > HorizontalMaxSpeed)
	{
		Velocity = Velocity.GetSafeNormal() * HorizontalMaxSpeed;
	}

	if (HasCustomGravity() == true)
	{
		SetGravitySpaceZ(Velocity, JumpOffJumpZFactor * JumpZVelocity);
	}
	else
	{
		Velocity.Z = JumpOffJumpZFactor * JumpZVelocity;
	}

	SetMovementMode(MOVE_Falling);
	bPerformingJumpOff = false;
}


// 엔진 기본은 무작위 방향. 밟고 있는 액터 중심에서 내 위치로 향하는 수평 방향(바깥쪽)으로 바꿈
FVector UNF_CharacterMovementComponent::GetBestDirectionOffActor(AActor* BaseActor) const
{
	if (IsValid(BaseActor) == false) return Super::GetBestDirectionOffActor(BaseActor);
	if (IsValid(CharacterOwner) == false) return Super::GetBestDirectionOffActor(BaseActor);

	const FVector AwayFromBase = ProjectToGravityFloor(CharacterOwner->GetActorLocation() - BaseActor->GetActorLocation());

	// 정확히 머리 꼭대기 중앙이면 방향을 정할 수 없으므로 엔진 기본(무작위)으로
	if (AwayFromBase.IsNearlyZero() == true) return Super::GetBestDirectionOffActor(BaseActor);

	return AwayFromBase.GetSafeNormal();
}


// 기절 태그가 있으면 기어가기 속도. 태그는 서버·클라 모두에 복제되므로 양쪽이 같은 값으로 계산함
float UNF_CharacterMovementComponent::GetMaxSpeed() const
{
	const UAbilitySystemComponent* AbilitySystemComponent = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	if (IsValid(AbilitySystemComponent) == false) return Super::GetMaxSpeed();

	if (AbilitySystemComponent->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed) == true) return DownedCrawlSpeed;

	return Super::GetMaxSpeed();
}


// 기절·사망 태그가 있으면 점프 시도 자체를 거부
bool UNF_CharacterMovementComponent::CanAttemptJump() const
{
	if (IsSkillMovementBlocked()) return false;
	const UAbilitySystemComponent* AbilitySystemComponent = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	if (IsValid(AbilitySystemComponent) == false) return Super::CanAttemptJump();

	if (AbilitySystemComponent->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed) == true) return false;
	
	// 사망 태그가 있으면 점프 시도 거부 (ConstrainInputAcceleration의 이동 막기와 같은 태그)
	if (AbilitySystemComponent->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead) == true) return false;

	return Super::CanAttemptJump();
}
