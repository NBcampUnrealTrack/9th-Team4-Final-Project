#include "GamePlay/Combat/Components/NF_TeamBarrierComponent.h"
#include "Components/PrimitiveComponent.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "GenericTeamAgentInterface.h"
#include "Net/UnrealNetwork.h"
#include "Player/State/NF_PlayerState.h"

namespace
{
	struct FNF_BarrierProjectile
	{
		TWeakObjectPtr<UPrimitiveComponent> Collision;
		TWeakObjectPtr<AActor> Attacker;
		int32 TeamID = INDEX_NONE;
	};
	TArray<TWeakObjectPtr<UNF_TeamBarrierComponent>> Barriers;
	TArray<FNF_BarrierProjectile> Projectiles;

	int32 NFResolveBarrierTeam(const AActor* Actor)
	{
		// Owner chains cover weapons and execution actors. Instigator covers projectiles.
		TSet<const AActor*> Visited;
		TArray<const AActor*> Pending;
		if (IsValid(Actor)) { Pending.Add(Actor); }
		while (!Pending.IsEmpty() && Visited.Num() < 16)
		{
			const AActor* Current = Pending.Pop(EAllowShrinking::No);
			if (!IsValid(Current) || Visited.Contains(Current)) { continue; }
			Visited.Add(Current);
			const ANF_PlayerState* State = Cast<ANF_PlayerState>(Current);
			if (const APawn* Pawn = Cast<APawn>(Current)) { State = Pawn->GetPlayerState<ANF_PlayerState>(); }
			if (const AController* Controller = Cast<AController>(Current)) { State = Controller->GetPlayerState<ANF_PlayerState>(); }
			if (State && State->GetNFTeamID() > 0) { return State->GetNFTeamID(); }
			const FGenericTeamId Generic = FGenericTeamId::GetTeamIdentifier(Current);
			if (Generic != FGenericTeamId::NoTeam) { return Generic.GetId(); }
			if (IsValid(Current->GetOwner())) { Pending.Add(Current->GetOwner()); }
			if (IsValid(Current->GetInstigator())) { Pending.Add(Current->GetInstigator()); }
		}
		return INDEX_NONE;
	}

	void NFPruneBarrierRegistry()
	{
		Barriers.RemoveAll([](const auto& Barrier) { return !Barrier.IsValid(); });
		Projectiles.RemoveAll([](const FNF_BarrierProjectile& Projectile) { return !Projectile.Collision.IsValid(); });
	}
}

UNF_TeamBarrierComponent::UNF_TeamBarrierComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UNF_TeamBarrierComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UNF_TeamBarrierComponent, TeamID);
}

void UNF_TeamBarrierComponent::BeginPlay()
{
	Super::BeginPlay();
	NFPruneBarrierRegistry();
	Barriers.AddUnique(this);
	if (GetOwner()->HasAuthority()) { TeamID = NFResolveBarrierTeam(GetOwner()); }
	RefreshProjectiles();
}

void UNF_TeamBarrierComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	Barriers.Remove(this);
	// Undo only this component's movement exclusions when removed from a live actor.
	for (const FNF_BarrierProjectile& Projectile : Projectiles)
	{
		if (Projectile.Collision.IsValid() && Projectile.Collision->GetWorld() == GetWorld())
		{
			Projectile.Collision->IgnoreActorWhenMoving(GetOwner(), false);
		}
	}
	Super::EndPlay(Reason);
}

bool UNF_TeamBarrierComponent::AllowsAttackFrom(const AActor* Attacker) const
{
	if (!IsValid(Attacker) || !IsValid(GetOwner()) || Attacker->GetWorld() != GetWorld()) { return false; }
	return AllowsTeam(NFResolveBarrierTeam(Attacker));
}

bool UNF_TeamBarrierComponent::AllowsTeam(int32 AttackTeam) const
{
	const int32 BarrierTeam = TeamID != INDEX_NONE ? TeamID : NFResolveBarrierTeam(GetOwner());
	return AttackTeam != INDEX_NONE && BarrierTeam != INDEX_NONE && AttackTeam == BarrierTeam;
}

void UNF_TeamBarrierComponent::OnRep_Team() { RefreshProjectiles(); }

void UNF_TeamBarrierComponent::RefreshProjectiles()
{
	NFPruneBarrierRegistry();
	for (const FNF_BarrierProjectile& Projectile : Projectiles)
	{
		if (Projectile.Collision->GetWorld() == GetWorld())
		{
			const int32 AttackTeam = Projectile.TeamID != INDEX_NONE ? Projectile.TeamID : NFResolveBarrierTeam(Projectile.Attacker.Get());
			Projectile.Collision->IgnoreActorWhenMoving(GetOwner(), AllowsTeam(AttackTeam));
		}
	}
}

void UNF_TeamBarrierComponent::RegisterProjectile(UPrimitiveComponent* Collision, AActor* Attacker)
{
	if (!IsValid(Collision) || !IsValid(Attacker)) { return; }
	NFPruneBarrierRegistry();
	const int32 AttackTeam = NFResolveBarrierTeam(Attacker);
	FNF_BarrierProjectile* Existing = Projectiles.FindByPredicate([Collision](const FNF_BarrierProjectile& P) { return P.Collision == Collision; });
	if (Existing) { Existing->Attacker = Attacker; Existing->TeamID = AttackTeam; }
	else { Projectiles.Add({Collision, Attacker, AttackTeam}); }
	for (const auto& Barrier : Barriers)
	{
		if (Barrier->GetWorld() == Collision->GetWorld())
		{
			Collision->IgnoreActorWhenMoving(Barrier->GetOwner(), Barrier->AllowsAttackFrom(Attacker));
		}
	}
}

void UNF_TeamBarrierComponent::AddFriendlyBarriersToQuery(const AActor* Attacker, FCollisionQueryParams& Params)
{
	Params.AddIgnoredActors(GetFriendlyBarriers(Attacker));
}

TArray<AActor*> UNF_TeamBarrierComponent::GetFriendlyBarriers(const AActor* Attacker)
{
	NFPruneBarrierRegistry();
	TArray<AActor*> Result;
	for (const auto& Barrier : Barriers)
	{
		if (Barrier->AllowsAttackFrom(Attacker)) { Result.Add(Barrier->GetOwner()); }
	}
	return Result;
}

bool UNF_TeamBarrierComponent::IsAreaDamageBlocked(const AActor* Attacker, const AActor* Target,
	FVector Origin, FVector TargetPoint, ECollisionChannel Channel)
{
	if (!IsValid(Attacker) || Origin.ContainsNaN() || TargetPoint.ContainsNaN()) { return false; }
	NFPruneBarrierRegistry();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(NF_TeamBarrierArea), false);
	for (const auto& Barrier : Barriers)
	{
		AActor* BarrierActor = Barrier->GetOwner();
		if (Barrier->GetWorld() != Attacker->GetWorld() || !IsValid(BarrierActor)
			|| BarrierActor == Target || !BarrierActor->GetActorEnableCollision() || Barrier->AllowsAttackFrom(Attacker)) { continue; }
		TInlineComponentArray<UPrimitiveComponent*> Components(BarrierActor);
		for (UPrimitiveComponent* Component : Components)
		{
			FHitResult Hit;
			if (Component->IsQueryCollisionEnabled() && Component->GetCollisionResponseToChannel(Channel) == ECR_Block
				&& Component->LineTraceComponent(Hit, Origin, TargetPoint, Params)) { return true; }
		}
	}
	return false;
}
