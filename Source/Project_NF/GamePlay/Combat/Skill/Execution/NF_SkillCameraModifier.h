#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "NF_SkillCameraModifier.generated.h"

class APawn;
class UCurveFloat;

// 카메라/무기 줌의 원본 FOV를 수정하지 않고 최종 화면에 변화량만 더한다.
UCLASS(NotBlueprintable, Transient)
class PROJECT_NF_API UNF_SkillCameraModifier : public UCameraModifier
{
	GENERATED_BODY()
public:
	UNF_SkillCameraModifier();
	void PlayCurve(APawn* Avatar, UCurveFloat* Curve, float Age, float Duration, float ReturnDuration, bool bHoldUntilStopped);
	void ReturnToBase(float Duration);
	void ReturnAndRemove(float Duration);
	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;

private:
	float SampleOffset(double Now) const;
	void RemoveFromCamera();
	UPROPERTY(Transient) TObjectPtr<UCurveFloat> ActiveCurve;
	TWeakObjectPtr<APawn> SourceAvatar;
	FTimerHandle RemovalTimer;
	double LocalStartedAt = 0.;
	float StartAge = 0.f;
	float CurveDuration = 0.f;
	float ReturnDuration = 0.2f;
	float InitialCorrection = 0.f;
	float CorrectionDuration = 0.1f;
	float ReturnOffset = 0.f;
	bool bReturning = true;
	bool bHoldAtEnd = false;
};
