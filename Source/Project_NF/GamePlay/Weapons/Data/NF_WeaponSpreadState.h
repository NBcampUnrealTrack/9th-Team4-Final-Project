#pragma once

#include "CoreMinimal.h"
#include "NF_WeaponSpreadState.generated.h"

USTRUCT()
struct FNF_WeaponSpreadState
{
	GENERATED_BODY()

	UPROPERTY()
	float Fraction = 0.f;

	UPROPERTY()
	double ServerTime = 0.0;

	float GetFraction(double Now, float RecoverySpeed) const
	{
		return FMath::Clamp(Fraction - static_cast<float>(FMath::Max(0.0, Now - ServerTime))
			* FMath::Max(0.f, RecoverySpeed), 0.f, 1.f);
	}

	float GetShotFraction(double Now, float RecoverySpeed, float PerShot) const
	{
		return FMath::Clamp(GetFraction(Now, RecoverySpeed) + FMath::Clamp(PerShot, 0.f, 1.f), 0.f, 1.f);
	}
};
