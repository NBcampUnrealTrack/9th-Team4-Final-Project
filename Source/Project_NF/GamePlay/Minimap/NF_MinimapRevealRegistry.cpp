#include "NF_MinimapRevealRegistry.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/SpectatorPawn.h"
#include "Player/State/NF_PlayerState.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Common/GAS/GameplayEffect/NFGE_TacticalSkills.h"
#include "GamePlay/Skill/Execution/Targeting/NF_TacticalTargeting.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GamePlay/Minimap/Data/NF_MinimapRevealDataAsset.h"
#include "NF_MinimapSettings.h"

namespace
{
	struct FMinimapObserverView
	{
		APawn* Pawn = nullptr;
		FMinimalViewInfo View;

		bool CanSee(UWorld* World, APawn* Target, float MaxDistance) const
		{
			const FVector Body = Target->GetActorLocation();
			const FVector Head = Target->GetPawnViewLocation();
			const FVector Points[] = { Body, Head, (Body + Head) * 0.5 };
			const FRotationMatrix Rotation(View.Rotation);
			const FVector Forward = Rotation.GetUnitAxis(EAxis::X);
			const FVector Right = Rotation.GetUnitAxis(EAxis::Y);
			const FVector Up = Rotation.GetUnitAxis(EAxis::Z);
			const double TanHalfFOV = FMath::Tan(FMath::DegreesToRadians(View.FOV * 0.5));
			FCollisionQueryParams Params(SCENE_QUERY_STAT(NF_MinimapCameraSight), false, Pawn);
			TArray<AActor*> Attached;
			Pawn->GetAttachedActors(Attached, true, true);
			Params.AddIgnoredActors(Attached);
			for (const FVector& Point : Points)
			{
				if (Point.ContainsNaN()) { continue; }
				const FVector Offset = Point - View.Location;
				const double Depth = FVector::DotProduct(Offset, Forward);
				if (Depth <= UE_SMALL_NUMBER || (MaxDistance > 0.f && Offset.SizeSquared() > FMath::Square(static_cast<double>(MaxDistance)))) { continue; }
				if (FMath::Abs(FVector::DotProduct(Offset, Right)) > Depth * TanHalfFOV
					|| FMath::Abs(FVector::DotProduct(Offset, Up)) > Depth * TanHalfFOV / View.AspectRatio) { continue; }
				FHitResult Hit;
				if (!World->LineTraceSingleByChannel(Hit, View.Location, Point, ECC_Visibility, Params) || Hit.GetActor() == Target) { return true; }
			}
			return false;
		}
	};

	bool MakeMinimapObserverView(APawn* Pawn, APlayerController* Controller, FMinimapObserverView& Out)
	{
		if (!IsValid(Controller) || Controller->GetPawn() != Pawn) { return false; }
		// Do not share a spectator/cinematic view as the character's vision.
		if (Controller->GetViewTarget() && Controller->GetViewTarget() != Pawn) { return false; }
		Out.Pawn = Pawn;
		TArray<UCameraComponent*> Cameras;
		Pawn->GetComponents(Cameras);
		UCameraComponent* const* ActiveCamera = Cameras.FindByPredicate([](const UCameraComponent* Camera) { return Camera && Camera->IsActive(); });
		if (Controller->PlayerCameraManager && Controller->PlayerCameraManager->GetCameraCacheTime() > 0.f)
		{
			Out.View = Controller->PlayerCameraManager->GetCameraCacheView();
			// Engine client-side camera updates synchronize position/rotation, not lens settings.
			// Remote players use the server-known active camera's lens instead of the manager's default FOV.
			if (!Controller->IsLocalController() && ActiveCamera)
			{
				Out.View.FOV = (*ActiveCamera)->FieldOfView;
				Out.View.AspectRatio = (*ActiveCamera)->AspectRatio;
				Out.View.ProjectionMode = (*ActiveCamera)->ProjectionMode;
			}
		}
		else
		{
			if (ActiveCamera) { (*ActiveCamera)->GetCameraView(0.f, Out.View); }
			else
			{
				Pawn->GetActorEyesViewPoint(Out.View.Location, Out.View.Rotation);
				Out.View.Rotation = Controller->GetControlRotation();
			}
		}
		return !Out.View.Location.ContainsNaN() && !Out.View.Rotation.ContainsNaN()
			&& Out.View.ProjectionMode == ECameraProjectionMode::Perspective
			&& FMath::IsFinite(Out.View.FOV) && Out.View.FOV > 0.f && Out.View.FOV < 179.f
			&& FMath::IsFinite(Out.View.AspectRatio) && Out.View.AspectRatio > 0.f;
	}
}

// @owner: 이정준 (구현: Codex) | 2026-10-15
// 목적: 공개 사유를 서버에서 합산하고 클라이언트에는 허용된 좌표 스냅샷만 보관한다.
void UNF_MinimapRevealRegistry::Initialize(APlayerController* InRecipient, UNF_MinimapRevealDataAsset* InSettings)
{
	Recipient = InRecipient;
	RevealSettings = nullptr;
	if (!IsServer()) { return; }
	RevealSettings = InSettings;
	if (!RevealSettings)
	{
		const auto* Settings = GetDefault<UNF_MinimapSettings>();
		RevealSettings = Settings->RevealDataAsset.LoadSynchronous();
	}
	if (!RevealSettings) { RevealSettings = GetMutableDefault<UNF_MinimapRevealDataAsset>(); }
}

void UNF_MinimapRevealRegistry::UpdateDetection()
{
	if (!IsServer()) { return; }
	if (!IsValid(RevealSettings))
	{
		RemoveRevealSource(NearbyEnemySource);
		RemoveRevealSource(CameraEnemySource);
		return;
	}
	UpdateNearbyEnemies(RevealSettings->bRevealNearbyEnemies ? RevealSettings->NearbyEnemyRevealDistance : 0.f);
	UpdateCameraEnemies(RevealSettings->bRevealEnemiesInCameraView, RevealSettings->CameraEnemyRevealMaxDistance);
}
bool UNF_MinimapRevealRegistry::IsServer() const { return Recipient.IsValid() && Recipient->HasAuthority() && Recipient->GetWorld(); }
double UNF_MinimapRevealRegistry::Now() const { return Recipient.IsValid() && Recipient->GetWorld() ? Recipient->GetWorld()->GetTimeSeconds() : 0.0; }

int32 UNF_MinimapRevealRegistry::GetRecipientTeamID() const
{
	if (!Recipient.IsValid()) { return INDEX_NONE; }
	const auto* State = Recipient->GetPlayerState<ANF_PlayerState>();
	if (!State)
	{
		APawn* Pawn = Recipient->GetPawn();
		State = IsValid(Pawn) ? Pawn->GetPlayerState<ANF_PlayerState>() : nullptr;
	}
	return IsValid(State) ? State->NF_TeamID : INDEX_NONE;
}

bool UNF_MinimapRevealRegistry::RegisterReveal(FGuid SourceId, AActor* Target, ENF_MinimapRevealKind Kind, float Lifetime)
{
	if (!IsServer() || !SourceId.IsValid() || !IsValid(Target) || Target->IsActorBeingDestroyed()
		|| Target->GetWorld() != Recipient->GetWorld() || !FMath::IsFinite(Lifetime) || Lifetime < 0.0f) { return false; }
	FName TargetId;
	for (FReveal& Reveal : Reveals)
	{
		if (Reveal.Target.Get() != Target) { continue; }
		TargetId = Reveal.TargetId;
		if (Reveal.SourceId == SourceId)
		{
			Reveal.Kind = Kind; Reveal.ExpiresAt = Lifetime > 0.0f ? Now() + Lifetime : 0.0;
			return true;
		}
	}
	if (TargetId.IsNone()) { TargetId = FName(*FString::Printf(TEXT("Reveal_%llu"), static_cast<unsigned long long>(NextTargetId++))); }
	Reveals.Add({ SourceId, Target, TargetId, Kind, Lifetime > 0.0f ? Now() + Lifetime : 0.0 });
	return true;
}
void UNF_MinimapRevealRegistry::RemoveReveal(FGuid SourceId, AActor* Target)
{
	if (!IsServer()) { return; }
	Reveals.RemoveAll([&](const FReveal& Reveal) { return Reveal.SourceId == SourceId && Reveal.Target.Get() == Target; });
}
void UNF_MinimapRevealRegistry::RemoveRevealSource(FGuid SourceId)
{
	if (!IsServer()) { return; }
	Reveals.RemoveAll([&](const FReveal& Reveal) { return Reveal.SourceId == SourceId; });
}
void UNF_MinimapRevealRegistry::UpdateRevealSource(FGuid SourceId, const TArray<AActor*>& Targets, ENF_MinimapRevealKind Kind, float Lifetime)
{
	if (!IsServer() || !SourceId.IsValid() || !FMath::IsFinite(Lifetime) || Lifetime <= 0.0f) { return; }
	Reveals.RemoveAll([&](const FReveal& Reveal) { return Reveal.SourceId == SourceId && !Targets.Contains(Reveal.Target.Get()); });
	for (AActor* Target : Targets) { RegisterReveal(SourceId, Target, Kind, Lifetime); }
}
void UNF_MinimapRevealRegistry::UpdateNearbyEnemies(float Radius)
{
	if (!IsServer()) { return; }
	APawn* Viewer = Recipient->GetPawn();
	const auto* ViewerState = IsValid(Viewer) ? Viewer->GetPlayerState<ANF_PlayerState>() : nullptr;
	const auto* GameState = Recipient->GetWorld()->GetGameState();
	const auto IsDead = [](const ANF_PlayerState* State)
	{
		const auto* ASC = State ? State->GetAbilitySystemComponent() : nullptr;
		return ASC && (ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death)
			|| ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead));
	};
	if (!FMath::IsFinite(Radius) || Radius <= 0.f || !IsValid(Viewer) || Viewer->IsActorBeingDestroyed()
		|| Viewer->IsA<ASpectatorPawn>() || !IsValid(ViewerState) || ViewerState->NF_TeamID < 1
		|| IsDead(ViewerState) || !IsValid(GameState) || Viewer->GetActorLocation().ContainsNaN())
	{
		RemoveRevealSource(NearbyEnemySource);
		return;
	}
	const double RadiusSquared = static_cast<double>(Radius) * Radius;
	// Each recipient gets the union of all living teammates' detection ranges.
	// Keep the viewer explicitly: PlayerArray may not contain its state yet during login.
	TArray<FVector> ObserverLocations { Viewer->GetActorLocation() };
	for (const auto& Entry : GameState->PlayerArray)
	{
		const auto* State = Cast<ANF_PlayerState>(Entry.Get());
		if (!IsValid(State) || State == ViewerState || State->NF_TeamID != ViewerState->NF_TeamID || IsDead(State)) { continue; }
		APawn* Observer = State->GetPawn();
		if (!IsValid(Observer) || Observer->IsActorBeingDestroyed() || Observer->IsA<ASpectatorPawn>()
			|| Observer->GetWorld() != Viewer->GetWorld() || Observer->GetActorLocation().ContainsNaN()) { continue; }
		ObserverLocations.Add(Observer->GetActorLocation());
	}
	TArray<AActor*> Targets;
	for (const auto& Entry : GameState->PlayerArray)
	{
		const auto* State = Cast<ANF_PlayerState>(Entry.Get());
		if (!IsValid(State) || State == ViewerState || State->NF_TeamID < 1
			|| State->NF_TeamID == ViewerState->NF_TeamID || IsDead(State)) { continue; }
		auto* Target = State->GetPawn();
		if (!IsValid(Target) || Target == Viewer || Target->IsActorBeingDestroyed() || Target->IsA<ASpectatorPawn>()
			|| Target->GetWorld() != Viewer->GetWorld() || Target->GetActorLocation().ContainsNaN()) { continue; }
		const FVector TargetLocation = Target->GetActorLocation();
		if (ObserverLocations.ContainsByPredicate([&](const FVector& Location)
			{ return FVector::DistSquared2D(Location, TargetLocation) <= RadiusSquared; }))
		{
			Targets.Add(Target);
		}
	}
	// Reconcile only this reason. Existing clairvoyance/key reveals retain their own lifetime.
	UpdateRevealSource(NearbyEnemySource, Targets, ENF_MinimapRevealKind::NearbyEnemy, 0.6f);
}

void UNF_MinimapRevealRegistry::UpdateCameraEnemies(bool bEnabled, float MaxDistance)
{
	if (!IsServer()) { return; }
	UWorld* World = Recipient->GetWorld();
	APawn* Viewer = Recipient->GetPawn();
	const auto* ViewerState = IsValid(Viewer) ? Viewer->GetPlayerState<ANF_PlayerState>() : nullptr;
	const auto* GameState = World->GetGameState();
	const auto IsDead = [](const ANF_PlayerState* State)
	{
		const auto* ASC = State ? State->GetAbilitySystemComponent() : nullptr;
		return ASC && (ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death)
			|| ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead));
	};
	const auto IsUsablePawn = [World](const APawn* Pawn)
	{
		return IsValid(Pawn) && !Pawn->IsActorBeingDestroyed() && !Pawn->IsA<ASpectatorPawn>()
			&& Pawn->GetWorld() == World && !Pawn->GetActorLocation().ContainsNaN();
	};
	if (!bEnabled || !FMath::IsFinite(MaxDistance) || MaxDistance < 0.f || !IsUsablePawn(Viewer)
		|| !IsValid(ViewerState) || ViewerState->NF_TeamID < 1 || IsDead(ViewerState) || !IsValid(GameState))
	{
		RemoveRevealSource(CameraEnemySource); return;
	}
	TArray<FMinimapObserverView> Views;
	const auto AddObserver = [&Views](APawn* Pawn, APlayerController* Controller)
	{
		FMinimapObserverView View;
		if (MakeMinimapObserverView(Pawn, Controller, View)) { Views.Add(View); }
	};
	AddObserver(Viewer, Recipient.Get());
	for (const auto& Entry : GameState->PlayerArray)
	{
		const auto* State = Cast<ANF_PlayerState>(Entry.Get());
		if (!IsValid(State) || State == ViewerState || State->NF_TeamID != ViewerState->NF_TeamID || IsDead(State)) { continue; }
		APawn* Observer = State->GetPawn();
		if (IsUsablePawn(Observer)) { AddObserver(Observer, Cast<APlayerController>(Observer->GetController())); }
	}
	TArray<AActor*> Targets;
	for (const auto& Entry : GameState->PlayerArray)
	{
		const auto* State = Cast<ANF_PlayerState>(Entry.Get());
		if (!IsValid(State) || State->NF_TeamID < 1 || State->NF_TeamID == ViewerState->NF_TeamID || IsDead(State)) { continue; }
		APawn* Target = State->GetPawn();
		if (!IsUsablePawn(Target) || Target->IsHidden()) { continue; }
		if (Views.ContainsByPredicate([&](const FMinimapObserverView& View) { return View.CanSee(World, Target, MaxDistance); }))
		{
			Targets.Add(Target);
		}
	}
	UpdateRevealSource(CameraEnemySource, Targets, ENF_MinimapRevealKind::CameraVisibleEnemy, 0.6f);
}

void UNF_MinimapRevealRegistry::BuildServerSnapshot(TArray<FNF_MinimapRevealMarker>& Out)
{
	Out.Reset();
	if (!IsServer()) { return; }
	const double Time = Now();
	const UWorld* World = Recipient->GetWorld();
	Reveals.RemoveAll([Time, World](const FReveal& Reveal)
	{
		return !Reveal.Target.IsValid() || Reveal.Target->IsActorBeingDestroyed() || Reveal.Target->GetWorld() != World
			|| (Reveal.ExpiresAt > 0.0 && Reveal.ExpiresAt <= Time);
	});
	for (const FReveal& Reveal : Reveals)
	{
		const auto* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Reveal.Target.Get());
		if (TargetASC && TargetASC->HasMatchingGameplayTag(NFTacticalTags::Stealth)
			&& NFIsTacticalEnemy(Recipient->GetPawn(), Reveal.Target.Get())) { continue; }
		const FVector Location = Reveal.Target->GetActorLocation();
		if (Location.ContainsNaN()) { continue; }
		FNF_MinimapRevealMarker* Marker = Out.FindByPredicate([&](const FNF_MinimapRevealMarker& Existing) { return Existing.TargetId == Reveal.TargetId; });
		if (!Marker)
		{
			Marker = &Out.AddDefaulted_GetRef(); Marker->TargetId = Reveal.TargetId;
			Marker->WorldLocation = Location; Marker->Kind = Reveal.Kind;
		}
		else if (Reveal.Kind == ENF_MinimapRevealKind::EscapeKey) { Marker->Kind = Reveal.Kind; }
		const auto* Pawn = Cast<APawn>(Reveal.Target.Get());
		Marker->PlayerState = Pawn ? Pawn->GetPlayerState() : nullptr;
		const auto* State = Pawn ? Pawn->GetPlayerState<ANF_PlayerState>() : nullptr;
		Marker->PlayerTeamID = State ? State->NF_TeamID : INDEX_NONE;
	}
	Out.Sort([](const FNF_MinimapRevealMarker& A, const FNF_MinimapRevealMarker& B) { return A.TargetId.LexicalLess(B.TargetId); });
}
void UNF_MinimapRevealRegistry::ReceiveSnapshot(const TArray<FNF_MinimapRevealMarker>& Markers, float ValidForSeconds)
{
	if (!Recipient.IsValid() || !Recipient->IsLocalController() || !FMath::IsFinite(ValidForSeconds) || ValidForSeconds <= 0.0f) { return; }
	ReceivedMarkers = Markers;
	ReceivedUntil = Now() + ValidForSeconds;
	OnRevealsChanged.Broadcast();
}
TArray<FNF_MinimapRevealMarker> UNF_MinimapRevealRegistry::GetVisibleMarkers() const
{
	return Now() < ReceivedUntil ? ReceivedMarkers : TArray<FNF_MinimapRevealMarker>();
}

void UNF_MinimapRevealRegistry::ReceiveTeamPing(ANF_PlayerState* Sender, int32 TeamID, FVector Location, float Lifetime)
{
	if (!Recipient.IsValid() || !Recipient->IsLocalController() || !IsValid(Sender)
		|| TeamID < 1 || GetRecipientTeamID() != TeamID || Sender->NF_TeamID != TeamID || Location.ContainsNaN()
		|| !FMath::IsFinite(Lifetime) || Lifetime <= 0.f) { return; }
	const double Time = Now();
	TeamPings.RemoveAll([Time, Sender](const FTeamPing& Ping)
	{
		return !Ping.Sender.IsValid() || Ping.ExpiresAt <= Time || Ping.Sender.Get() == Sender;
	});
	TeamPings.Add({Sender, TeamID, Location, Time + Lifetime});
	OnRevealsChanged.Broadcast();
}

TArray<FNF_MinimapMarker> UNF_MinimapRevealRegistry::GetVisibleTeamPings() const
{
	TArray<FNF_MinimapMarker> Out;
	if (!Recipient.IsValid() || !Recipient->IsLocalController()) { return Out; }
	const int32 LocalTeam = GetRecipientTeamID();
	if (LocalTeam < 1) { return Out; }
	for (const auto& Ping : TeamPings)
	{
		if (!Ping.Sender.IsValid() || Ping.Sender->NF_TeamID != Ping.TeamID
			|| Ping.TeamID != LocalTeam || Ping.ExpiresAt <= Now()) { continue; }
		auto& Marker = Out.AddDefaulted_GetRef();
		Marker.Id = FName(*FString::Printf(TEXT("TeamPing_%s"), *Ping.Sender->GetName()));
		Marker.Type = ENF_MinimapMarkerType::Ping;
		Marker.WorldLocation = Ping.Location;
		Marker.Size = 20.f;
	}
	return Out;
}
void UNF_MinimapRevealRegistry::ExpireClientSnapshot()
{
	if (ReceivedMarkers.IsEmpty() || Now() < ReceivedUntil) { return; }
	ReceivedMarkers.Reset(); OnRevealsChanged.Broadcast();
}
void UNF_MinimapRevealRegistry::Clear()
{
	Reveals.Reset(); ReceivedMarkers.Reset(); ReceivedUntil = 0.0;
	TeamPings.Reset();
	OnRevealsChanged.Broadcast();
}
