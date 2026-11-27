#pragma once

#include "CoreMinimal.h"
#include "NF_SkillSoundSettings.generated.h"

class USoundBase;
class USoundAttenuation;

// 사운드 미지정 시 생략. Attenuation 미지정 시 사운드 에셋 자체 설정을 사용한다.
USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_SkillSoundSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<USoundBase> Sound = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<USoundAttenuation> Attenuation = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.0"))
	float VolumeMultiplier = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.01"))
	float PitchMultiplier = 1.f;

	bool HasValidMultipliers() const
	{
		return FMath::IsFinite(VolumeMultiplier) && VolumeMultiplier >= 0.f
			&& FMath::IsFinite(PitchMultiplier) && PitchMultiplier >= 0.01f;
	}
};
