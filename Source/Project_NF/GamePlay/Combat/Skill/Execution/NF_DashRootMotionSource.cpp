#include "GamePlay/Combat/Skill/Execution/NF_DashRootMotionSource.h"

FNF_DashRootMotionSource::FNF_DashRootMotionSource()
{
	// Base NetSerialize does not transmit Settings; initialize these on every peer.
	Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
	Settings.SetFlag(ERootMotionSourceSettingsFlags::UseSensitiveLiftoffCheck);
}

FRootMotionSource* FNF_DashRootMotionSource::Clone() const
{
	return new FNF_DashRootMotionSource(*this);
}

UScriptStruct* FNF_DashRootMotionSource::GetScriptStruct() const
{
	return StaticStruct();
}

bool FNF_DashRootMotionSource::Matches(const FRootMotionSource* Other) const
{
	if (!FRootMotionSource_ConstantForce::Matches(Other)) { return false; }
	const auto* Dash = static_cast<const FNF_DashRootMotionSource*>(Other);
	return FMath::IsNearlyEqual(HoldDuration, Dash->HoldDuration)
		&& EndVelocity.Equals(Dash->EndVelocity, 0.1f);
}

bool FNF_DashRootMotionSource::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	if (!FRootMotionSource_ConstantForce::NetSerialize(Ar, Map, bOutSuccess)) { return false; }
	Ar << HoldDuration;
	Ar << EndVelocity;
	bOutSuccess = !Ar.IsError() && FMath::IsFinite(Duration) && Duration > 0.f
		&& FMath::IsFinite(HoldDuration) && HoldDuration >= 0.f && HoldDuration < Duration
		&& !Force.ContainsNaN() && !EndVelocity.ContainsNaN();
	return true;
}

FVector FNF_DashRootMotionSource::IntegratedVelocity(float Time) const
{
	const float Hold = FMath::Clamp(HoldDuration, 0.f, Duration);
	const float RampDuration = FMath::Max(Duration - Hold, UE_SMALL_NUMBER);
	const float RampTime = FMath::Clamp(Time - Hold, 0.f, RampDuration);
	return Force * (FMath::Clamp(Time, 0.f, Hold) + RampTime)
		+ (EndVelocity - Force) * (0.5f * RampTime * RampTime / RampDuration)
		+ EndVelocity * FMath::Max(Time - Duration, 0.f);
}

void FNF_DashRootMotionSource::PrepareRootMotion(float SimulationTime, float MovementTickTime,
	const ACharacter& Character, const UCharacterMovementComponent& MoveComponent)
{
	RootMotionParams.Clear();
	if (SimulationTime > 0.f && MovementTickTime > UE_SMALL_NUMBER)
	{
		// Integrate across phase boundaries so travel is independent of movement tick rate.
		const FVector Velocity = (IntegratedVelocity(GetTime() + SimulationTime)
			- IntegratedVelocity(GetTime())) / MovementTickTime;
		RootMotionParams.Set(FTransform(Velocity));
	}
	SetTime(GetTime() + SimulationTime);
}
