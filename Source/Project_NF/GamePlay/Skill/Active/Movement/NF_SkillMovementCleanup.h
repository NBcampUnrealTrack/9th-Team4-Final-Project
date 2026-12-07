#pragma once

#include "GameFramework/CharacterMovementComponent.h"

// Remove residual skill speed without cancelling an ongoing jump or fall.
inline void NFClampSkillHorizontalVelocity(UCharacterMovementComponent* Movement, float MaxSpeed)
{
	if (!IsValid(Movement) || !FMath::IsFinite(MaxSpeed) || MaxSpeed < 0.f) { return; }
	const FVector Horizontal = FVector(Movement->Velocity.X, Movement->Velocity.Y, 0.f).GetClampedToMaxSize(MaxSpeed);
	Movement->Velocity.X = Horizontal.X;
	Movement->Velocity.Y = Horizontal.Y;
	Movement->UpdateComponentVelocity();
}
