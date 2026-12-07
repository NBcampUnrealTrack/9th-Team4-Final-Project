#pragma once

#include "Camera/CameraComponent.h"
#include "Player/Character/NF_Player.h"

// The locally controlled player's camera is authoritative only for selecting a target.
// Remote/server validation keeps using the avatar's eyes, never a remote camera transform.
inline void NFGetSkillViewPoint(AActor* Avatar, FVector& Location, FRotator& Rotation)
{
	Location = FVector::ZeroVector;
	Rotation = FRotator::ZeroRotator;
	if (!IsValid(Avatar)) { return; }
	if (const ANF_Player* Player = Cast<ANF_Player>(Avatar);
		Player && Player->GetNetMode() != NM_DedicatedServer && Player->IsLocallyControlled()
		&& IsValid(Player->CameraComponent))
	{
		Location = Player->CameraComponent->GetComponentLocation();
		Rotation = Player->CameraComponent->GetComponentRotation();
		return;
	}
	Avatar->GetActorEyesViewPoint(Location, Rotation);
}
