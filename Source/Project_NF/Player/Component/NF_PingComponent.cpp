#include "Player/Component/NF_PingComponent.h"

#include "Camera/CameraComponent.h"
#include "CollisionQueryParams.h"
#include "DrawDebugHelpers.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Player/Character/NF_Player.h"
#include "Project_NF.h"

UNF_PingComponent::UNF_PingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
	bAutoActivate = true;
}

void UNF_PingComponent::BeginPlay()
{
	Super::BeginPlay();
	RefreshInputBinding();
}

APlayerController* UNF_PingComponent::GetLocalController() const
{
	const auto* Pawn = Cast<APawn>(GetOwner());
	if (!IsActive() || !IsValid(Pawn) || Pawn->IsActorBeingDestroyed() || !Pawn->IsLocallyControlled()) { return nullptr; }
	auto* Controller = Cast<APlayerController>(Pawn->GetController());
	return IsValid(Controller) && Controller->IsLocalController() && Controller->GetPawn() == Pawn ? Controller : nullptr;
}

void UNF_PingComponent::RefreshInputBinding()
{
	auto* Controller = GetLocalController();
	if (Controller && Controller == InputController.Get() && IsValid(PingInput)) { return; }
	RemoveInputBinding();
	if (!Controller) { return; }
	auto* LocalPlayer = Controller->GetLocalPlayer();
	auto* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!Subsystem) { return; }

	TemporaryMapping = NewObject<UInputMappingContext>(this);
	PingAction = NewObject<UInputAction>(this);
	PingAction->ValueType = EInputActionValueType::Boolean;
	PingAction->bConsumeInput = true;
	TemporaryMapping->MapKey(PingAction, EKeys::E);
	PingInput = NewObject<UEnhancedInputComponent>(Controller);
	PingInput->Priority = 100;
	PingInput->bBlockInput = false;
	PingInput->RegisterComponent();
	PingInput->BindAction(PingAction, ETriggerEvent::Started, this, &ThisClass::HandlePingInput);
	InputController = Controller;
	InputSubsystem = Subsystem;
	Controller->PushInputComponent(PingInput);
	FModifyContextOptions Options;
	Options.bIgnoreAllPressedKeysUntilRelease = true;
	Options.bForceImmediately = true;
	Subsystem->AddMappingContext(TemporaryMapping, 100, Options);
}

void UNF_PingComponent::RemoveInputBinding()
{
	PingExpiresAt = 0.0;
	LastPingController.Reset();
	if (InputSubsystem.IsValid() && TemporaryMapping)
	{
		FModifyContextOptions Options;
		Options.bIgnoreAllPressedKeysUntilRelease = true;
		Options.bForceImmediately = true;
		InputSubsystem->RemoveMappingContext(TemporaryMapping, Options);
	}
	if (InputController.IsValid() && PingInput) { InputController->PopInputComponent(PingInput); }
	if (IsValid(PingInput)) { PingInput->DestroyComponent(); }
	PingInput = nullptr;
	TemporaryMapping = nullptr;
	PingAction = nullptr;
	InputController.Reset();
	InputSubsystem.Reset();
}

void UNF_PingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	// Possession and the local-player subsystem can become available after BeginPlay.
	RefreshInputBinding();
}

void UNF_PingComponent::HandlePingInput()
{
	FVector Location;
	TryPing(Location);
}

bool UNF_PingComponent::TryPing(FVector& OutLocation)
{
	OutLocation = FVector::ZeroVector;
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
	OutLocation = LastPingLocation;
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
	RemoveInputBinding();
	Super::EndPlay(EndPlayReason);
}

void UNF_PingComponent::Deactivate()
{
	RemoveInputBinding();
	Super::Deactivate();
}

void UNF_PingComponent::OnUnregister()
{
	RemoveInputBinding();
	Super::OnUnregister();
}
