#include "Player/Component/NF_PingComponent.h"

#include "Camera/CameraComponent.h"
#include "CollisionQueryParams.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/SpectatorPawn.h"
#include "Player/State/NF_PlayerState.h"
#include "UI/Minimap/NF_MinimapRevealRegistry.h"
#include "GameFramework/PlayerController.h"
#include "Player/Character/NF_Player.h"
#include "Player/Controller/NF_PlayerController.h"
#include "Project_NF.h"

UNF_PingComponent::UNF_PingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	bAutoActivate = true;
	SetIsReplicatedByDefault(true);
}

APlayerController* UNF_PingComponent::GetLocalController() const
{
	const auto* Pawn = Cast<APawn>(GetOwner());
	if (!IsActive() || !IsValid(Pawn) || Pawn->IsActorBeingDestroyed() || !Pawn->IsLocallyControlled()) { return nullptr; }
	auto* Controller = Cast<APlayerController>(Pawn->GetController());
	return IsValid(Controller) && Controller->IsLocalController() && Controller->GetPawn() == Pawn ? Controller : nullptr;
}

void UNF_PingComponent::ClearLocalPing()
{
	PingExpiresAt = 0.0;
	LastPingController.Reset();
}

bool UNF_PingComponent::TryPing()
{
	auto* Controller = GetLocalController();
	if (!Controller || !GetWorld() || !FMath::IsFinite(TraceDistance) || TraceDistance <= 0.f) { return false; }
	FVector Start;
	FRotator Rotation;
	const auto* Player = Cast<ANF_Player>(GetOwner());
	if (Player && IsValid(Player->CameraComponent))
	{
		Start = Player->CameraComponent->GetComponentLocation();
		Rotation = Player->CameraComponent->GetComponentRotation();
	}
	else { Controller->GetPlayerViewPoint(Start, Rotation); }
	if (Start.ContainsNaN() || Rotation.ContainsNaN()) { return false; }
	const FVector End = Start + Rotation.Vector() * TraceDistance;
	if (End.ContainsNaN()) { return false; }
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NF_PingTrace), false, GetOwner());
	TArray<AActor*> AttachedActors;
	GetOwner()->GetAttachedActors(AttachedActors, true, true);
	Params.AddIgnoredActors(AttachedActors);
	FHitResult Hit;
	bLastPingHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, TraceChannel, Params);
	LastPingLocation = bLastPingHit ? Hit.ImpactPoint : End;
	bHasLastPing = true;
	LastPingController = Controller;
	const float Lifetime = FMath::IsFinite(PingMarkerLifetime) ? FMath::Max(PingMarkerLifetime, 0.1f) : 5.f;
	PingExpiresAt = GetWorld()->GetTimeSeconds() + static_cast<double>(Lifetime);
	ServerRequestTeamPing(LastPingLocation);
	const float Duration = FMath::IsFinite(DebugDuration) ? FMath::Max(DebugDuration, 0.1f) : 5.f;
	const FString Message = FString::Printf(TEXT("[Ping] %s | X=%.1f Y=%.1f Z=%.1f | Target=%s"),
		bLastPingHit ? TEXT("HIT") : TEXT("NO HIT (range end)"),
		LastPingLocation.X, LastPingLocation.Y, LastPingLocation.Z, *GetNameSafe(Hit.GetActor()));
	if (GEngine) { GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), Duration, FColor::Cyan, Message); }
	UE_LOG(LogProject_NF, Log, TEXT("%s"), *Message);
	if (bDrawDebugTrace)
	{
		DrawDebugLine(GetWorld(), Start, LastPingLocation, FColor::Cyan, false, Duration);
		DrawDebugSphere(GetWorld(), LastPingLocation, 12.f, 12, FColor::Cyan, false, Duration);
	}
	return true;
}

void UNF_PingComponent::ServerRequestTeamPing_Implementation(FVector_NetQuantize RequestedLocation)
{
	APawn* Source = Cast<APawn>(GetOwner());
	auto* Controller = IsValid(Source) ? Cast<APlayerController>(Source->GetController()) : nullptr;
	ANF_PlayerState* Sender = IsValid(Source) ? Source->GetPlayerState<ANF_PlayerState>() : nullptr;
	if (!IsValid(Source) || !Source->HasAuthority() || !GetWorld() || Source->IsActorBeingDestroyed()
		|| Source->IsA<ASpectatorPawn>() || !IsValid(Sender) || Sender->NF_TeamID < 1
		|| !IsValid(Controller) || Controller->GetPawn() != Source || !IsActive() || RequestedLocation.ContainsNaN()
		|| !FMath::IsFinite(TraceDistance) || TraceDistance <= 0.f
		|| GetWorld()->GetTimeSeconds() < NextTeamPingTime) { return; }
	FVector Start;
	FRotator Rotation;
	const auto* Player = Cast<ANF_Player>(Source);
	if (Player && IsValid(Player->CameraComponent))
	{
		Start = Player->CameraComponent->GetComponentLocation();
		Rotation = Player->CameraComponent->GetComponentRotation();
	}
	else { Controller->GetPlayerViewPoint(Start, Rotation); }
	if (Start.ContainsNaN()) { return; }
	const FVector Delta = FVector(RequestedLocation) - Start;
	const double Distance = Delta.Size();
	if (!FMath::IsFinite(Distance) || Distance <= UE_SMALL_NUMBER) { return; }
	const FVector End = Start + Delta / Distance * FMath::Min(Distance, static_cast<double>(TraceDistance));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NF_TeamPing), false, Source);
	TArray<AActor*> Attached;
	Source->GetAttachedActors(Attached, true, true); Params.AddIgnoredActors(Attached);
	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, TraceChannel, Params);
	const FVector Location = bHit ? Hit.ImpactPoint : End;
	if (Location.ContainsNaN()) { return; }
	NextTeamPingTime = GetWorld()->GetTimeSeconds() + 0.2;
	const float Lifetime = FMath::IsFinite(PingMarkerLifetime) ? FMath::Max(PingMarkerLifetime, 0.1f) : 5.f;
	// No multicast: enemy clients never receive this coordinate.
	for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		auto* Receiver = It->Get();
		if (!IsValid(Receiver)) { continue; }
		const auto* State = Receiver->GetPlayerState<ANF_PlayerState>();
		if (!State)
		{
			APawn* ReceiverPawn = Receiver->GetPawn();
			State = IsValid(ReceiverPawn) ? ReceiverPawn->GetPlayerState<ANF_PlayerState>() : nullptr;
		}
		if (IsValid(State) && State->NF_TeamID == Sender->NF_TeamID)
		{
			APawn* ReceiverPawn = Receiver->GetPawn();
			auto* ReceiverPing = IsValid(ReceiverPawn) ? ReceiverPawn->FindComponentByClass<UNF_PingComponent>() : nullptr;
			if (IsValid(ReceiverPing) && ReceiverPing->GetIsReplicated())
			{
				ReceiverPing->ClientReceiveTeamPing(Sender, Sender->NF_TeamID, Location, Lifetime);
			}
		}
	}
}

void UNF_PingComponent::ClientReceiveTeamPing_Implementation(ANF_PlayerState* Sender, int32 TeamID,
	FVector_NetQuantize Location, float Lifetime)
{
	if (auto* Controller = Cast<ANF_PlayerController>(GetLocalController()))
	{
		Controller->GetMinimapRevealRegistry()->ReceiveTeamPing(Sender, TeamID, Location, Lifetime);
	}
}

bool UNF_PingComponent::GetActivePingLocation(FVector& OutLocation) const
{
	OutLocation = FVector::ZeroVector;
	const auto* Controller = GetLocalController();
	if (!bHasLastPing || !Controller || LastPingController.Get() != Controller || !GetWorld()
		|| GetWorld()->GetTimeSeconds() >= PingExpiresAt || LastPingLocation.ContainsNaN()) { return false; }
	OutLocation = LastPingLocation;
	return true;
}

void UNF_PingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearLocalPing();
	Super::EndPlay(EndPlayReason);
}

void UNF_PingComponent::Deactivate()
{
	ClearLocalPing();
	Super::Deactivate();
}

void UNF_PingComponent::OnUnregister()
{
	ClearLocalPing();
	Super::OnUnregister();
}
