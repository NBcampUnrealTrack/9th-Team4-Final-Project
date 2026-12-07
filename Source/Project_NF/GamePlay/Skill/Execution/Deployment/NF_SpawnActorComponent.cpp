#include "NF_SpawnActorComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GamePlay/Skill/Active/Utility/GravityField/NF_GravityFieldComponent.h"
#include "GamePlay/Skill/Active/Utility/GravityField/NF_GravityField.h"
#include "GamePlay/Skill/Execution/NF_SkillComposition.h"
#include "Project_NF.h"

UNF_SpawnActorComponent::UNF_SpawnActorComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	ActorClass = ANF_GravityField::StaticClass();
}

float UNF_SpawnActorComponent::GetPayloadRadius() const
{
	if (!ActorClass)
	{
		return 0.f;
	}

	TArray<UNF_GravityFieldComponent*> Fields;
	NF_GetCompositionComponents(ActorClass->GetDefaultObject<AActor>(), Fields);

	return Fields.Num() == 1 && Fields[0]->HasValidSettings() ? Fields[0]->Radius : 0.f;
}

bool UNF_SpawnActorComponent::HasValidSettings() const
{
	if (!ActorClass || ActorClass->HasAnyClassFlags(CLASS_Abstract) || !ActorClass->GetDefaultObject<AActor>()->GetIsReplicated()
		|| SpawnOffset.ContainsNaN() || !SpawnOffset.GetRotation().IsNormalized() || SpawnOffset.GetScale3D().GetMin() <= 0.f
		|| !FMath::IsFinite(SpawnedActorLifetime) || SpawnedActorLifetime < .1f)
	{
		return false;
	}

	TArray<UNF_GravityFieldComponent*> Fields;
	NF_GetCompositionComponents(ActorClass->GetDefaultObject<AActor>(), Fields);
	if (Fields.Num() > 1)
	{
		return false;
	}

	return Fields.IsEmpty() || Fields[0]->HasValidSettings();
}

AActor* UNF_SpawnActorComponent::SpawnAtTransform(AActor* SourceAvatar, const FTransform& Transform)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || GetOwner()->IsActorBeingDestroyed() || !GetWorld()
		|| bSpawnRequested || !HasValidSettings() || !IsValid(SourceAvatar) || SourceAvatar->GetWorld() != GetWorld()
		|| Transform.ContainsNaN() || !Transform.GetRotation().IsNormalized() || Transform.GetScale3D().GetMin() <= 0.f)
	{
		return nullptr;
	}

	bSpawnRequested = true; // Set before construction/BeginPlay, which can reenter gameplay callbacks.

	const FTransform SpawnTransform = SpawnOffset * Transform;

	AActor* Actor = GetWorld()->SpawnActorDeferred<AActor>(ActorClass, SpawnTransform, SourceAvatar,
		Cast<APawn>(SourceAvatar), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!IsValid(Actor))
	{
		return nullptr;
	}

	Spawned = Actor;
	Actor->FinishSpawning(SpawnTransform);
	if (!IsValid(Actor) || Actor->IsActorBeingDestroyed())
	{
		return nullptr;
	}

	TArray<UNF_GravityFieldComponent*> Fields;
	Actor->GetComponents(Fields);
	if (!Actor->GetIsReplicated() || Fields.Num() > 1)
	{
		Actor->Destroy();

		return nullptr;
	}

	float Lifetime = SpawnedActorLifetime;
	if (auto* Field = Fields.Num() == 1 ? Fields[0] : nullptr)
	{
		if (!Field->IsFieldActive() && !Field->StartField(SourceAvatar))
		{
			UE_LOG(LogProject_NF, Warning, TEXT("[SpawnActor] Gravity field initialization failed Actor=%s"), *GetNameSafe(Actor));
			Actor->Destroy();

			return nullptr;
		}

		Lifetime = FMath::Max(Lifetime, Field->GetFieldDuration() + 1.f);
	}

	// This actor is owned by the caster, not the projectile; stopping the projectile cannot remove it.
	Actor->SetLifeSpan(Lifetime);
	OnActorSpawned.Broadcast(Actor);

	return IsValid(Actor) && !Actor->IsActorBeingDestroyed() ? Actor : nullptr;
}
