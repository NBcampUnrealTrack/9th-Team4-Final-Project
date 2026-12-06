#pragma once

#include "CoreMinimal.h"
#include "GameFramework/RootMotionSource.h"
#include "NF_DashRootMotionSource.generated.h"

// Replicates the numeric speed envelope rather than a transient curve UObject.
USTRUCT()
struct PROJECT_NF_API FNF_DashRootMotionSource : public FRootMotionSource_ConstantForce
{
	GENERATED_BODY()

	FNF_DashRootMotionSource();

	UPROPERTY()
	float HoldDuration = 0.f;
	UPROPERTY()
	FVector EndVelocity = FVector::ZeroVector;

	virtual FRootMotionSource* Clone() const override;
	virtual UScriptStruct* GetScriptStruct() const override;
	virtual bool Matches(const FRootMotionSource* Other) const override;
	virtual bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess) override;
	virtual void PrepareRootMotion(float SimulationTime, float MovementTickTime,
		const ACharacter& Character, const UCharacterMovementComponent& MoveComponent) override;

private:
	FVector IntegratedVelocity(float Time) const;
};

template<>
struct TStructOpsTypeTraits<FNF_DashRootMotionSource> : TStructOpsTypeTraitsBase2<FNF_DashRootMotionSource>
{
	enum { WithNetSerializer = true, WithCopy = true };
};
