#include "GamePlay/Combat/Skill/Execution/NF_SkillCameraModifier.h"

#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"

namespace
{
	float SafeOffset(const UCurveFloat* Curve, float Time)
	{
		const float Value = Curve ? Curve->GetFloatValue(Time) : 0.f;
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, -120.f, 120.f) : 0.f;
	}
}

UNF_SkillCameraModifier::UNF_SkillCameraModifier()
{
	bExclusive = false;
	Priority = 255;
	AlphaInTime = AlphaOutTime = 0.f;
}

float UNF_SkillCameraModifier::SampleOffset(double Now) const
{
	const float Elapsed = static_cast<float>(FMath::Max(0., Now - LocalStartedAt));
	if (bReturning)
	{
		return ReturnDuration > 0.f ? ReturnOffset * (1.f - FMath::Clamp(Elapsed / ReturnDuration, 0.f, 1.f)) : 0.f;
	}
	const float Age = StartAge + Elapsed;
	if (Age >= CurveDuration)
	{
		// 다음 단계의 복제가 도착하기 전에는 차징 마지막 값을 유지한다.
		if (bHoldAtEnd) { return SafeOffset(ActiveCurve, CurveDuration); }
		return ReturnDuration > 0.f ? SafeOffset(ActiveCurve, CurveDuration)
			* (1.f - FMath::Clamp((Age - CurveDuration) / ReturnDuration, 0.f, 1.f)) : 0.f;
	}
	return SafeOffset(ActiveCurve, Age) + InitialCorrection * (1.f - FMath::Clamp(Elapsed / CorrectionDuration, 0.f, 1.f));
}

void UNF_SkillCameraModifier::PlayCurve(APawn* Avatar, UCurveFloat* Curve, float Age, float Duration, float InReturnDuration, bool bHoldUntilStopped)
{
	if (!CameraOwner || !CameraOwner->GetWorld() || !IsValid(Avatar) || !IsValid(Curve)) { return; }
	const double Now = CameraOwner->GetWorld()->GetTimeSeconds();
	const float PreviousOffset = SampleOffset(Now);
	CameraOwner->GetWorld()->GetTimerManager().ClearTimer(RemovalTimer);
	SourceAvatar = Avatar;
	ActiveCurve = Curve;
	LocalStartedAt = Now;
	StartAge = FMath::Max(0.f, Age);
	CurveDuration = FMath::Max(0.01f, Duration);
	ReturnDuration = FMath::IsFinite(InReturnDuration) ? FMath::Max(0.f, InReturnDuration) : 0.2f;
	// 직전 차징/복귀 상태에서 이어받아 첫 프레임 FOV가 튀지 않게 한다.
	InitialCorrection = PreviousOffset - SafeOffset(Curve, StartAge);
	CorrectionDuration = FMath::Clamp(CurveDuration - StartAge, 0.01f, 0.1f);
	bReturning = false;
	bHoldAtEnd = bHoldUntilStopped;
}

void UNF_SkillCameraModifier::ReturnToBase(float Duration)
{
	if (bReturning || !CameraOwner || !CameraOwner->GetWorld()) { return; }
	const double Now = CameraOwner->GetWorld()->GetTimeSeconds();
	ReturnOffset = SampleOffset(Now);
	LocalStartedAt = Now;
	ReturnDuration = FMath::IsFinite(Duration) ? FMath::Max(0.f, Duration) : 0.2f;
	ActiveCurve = nullptr;
	bReturning = true;
}

void UNF_SkillCameraModifier::ReturnAndRemove(float Duration)
{
	ReturnToBase(Duration);
	if (!CameraOwner || !CameraOwner->GetWorld()) { return; }
	// 전달 액터가 제거되어도 modifier 자체가 복귀를 끝낸 뒤 카메라에서 빠진다.
	CameraOwner->GetWorld()->GetTimerManager().SetTimer(RemovalTimer, this,
		&ThisClass::RemoveFromCamera, FMath::Max(0.01f, ReturnDuration + 0.05f), false);
}

void UNF_SkillCameraModifier::RemoveFromCamera()
{
	if (CameraOwner) { CameraOwner->RemoveCameraModifier(this); }
}

bool UNF_SkillCameraModifier::ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV)
{
	if (CameraOwner && CameraOwner->GetWorld() && SourceAvatar.IsValid()
		&& SourceAvatar->IsLocallyControlled() && GetViewTarget() == SourceAvatar.Get())
	{
		InOutPOV.FOV = FMath::Clamp(InOutPOV.FOV + SampleOffset(CameraOwner->GetWorld()->GetTimeSeconds()), 5.f, 170.f);
	}
	return false;
}
