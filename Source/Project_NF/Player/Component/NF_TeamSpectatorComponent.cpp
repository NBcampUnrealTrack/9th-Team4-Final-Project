#include "Player/Component/NF_TeamSpectatorComponent.h"

#include "Core/NF_GameState.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GamePlay/Combat/Components/NF_PlayerLifeComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Net/UnrealNetwork.h"
#include "Player/State/NF_PlayerState.h"
#include "TimerManager.h"

UNF_TeamSpectatorComponent::UNF_TeamSpectatorComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UNF_TeamSpectatorComponent::BeginPlay()
{
	Super::BeginPlay();
	const APlayerController* Controller = Cast<APlayerController>(GetOwner());
	if (IsValid(Controller) && Controller->HasAuthority())
	{
		GetWorld()->GetTimerManager().SetTimer(
			RefreshTimer, this, &ThisClass::RefreshSpectatorView, 0.2f, true);
	}
}

void UNF_TeamSpectatorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimer);
	}
	bCanCycleOpponents = false;
	ApplyLocalInputContext();
	Super::EndPlay(EndPlayReason);
}

void UNF_TeamSpectatorComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UNF_TeamSpectatorComponent, bCanCycleOpponents, COND_OwnerOnly);
}

APawn* UNF_TeamSpectatorComponent::GetAlivePawn(const ANF_GameState* GameState, const ANF_PlayerState* PlayerState)
{
	FNF_PlayerRespawnState RespawnState;
	if (!IsValid(PlayerState) || !GameState->GetPlayerRespawnState(PlayerState, RespawnState)
		|| RespawnState.PawnState != ENF_PlayerPawnState::Active) {return nullptr;}

	APawn* Pawn = PlayerState->GetPawn();
	if (!IsValid(Pawn) || Pawn->IsActorBeingDestroyed()){return nullptr;}

	const UNF_PlayerLifeComponent* Life = Pawn->FindComponentByClass<UNF_PlayerLifeComponent>();
	if (!IsValid(Life) || Life->GetLifeState() != ENFPlayerLifeState::Alive){return nullptr;}
	return Pawn;
}

void UNF_TeamSpectatorComponent::SetCameraTarget(APlayerController* Controller, APawn* Target)
{
	if (IsValid(Target) && !Target->IsActorBeingDestroyed() && Controller->GetViewTarget() != Target)
	{
		Controller->SetViewTarget(Target);
	}
}

void UNF_TeamSpectatorComponent::RefreshSpectatorView()
{
	UpdateSpectatorView(false);
}

void UNF_TeamSpectatorComponent::UpdateSpectatorView(bool bRequestNext)
{
	APlayerController* Controller = Cast<APlayerController>(GetOwner());
	if (!IsValid(Controller) || !Controller->HasAuthority()) return;

	const ANF_GameState* GameState = GetWorld()->GetGameState<ANF_GameState>();
	if (!IsValid(GameState)) return;
	
	if (GameState->GetMatchPhase() == ENF_MatchPhase::Finished)
	{
		SetCanCycleOpponents(false);
		GetWorld()->GetTimerManager().ClearTimer(RefreshTimer);
		return;
	}

	const ANF_PlayerState* Viewer = Controller->GetPlayerState<ANF_PlayerState>();
	FNF_PlayerRespawnState ViewerRespawn;
	if (!IsValid(Viewer) || !GameState->GetPlayerRespawnState(Viewer, ViewerRespawn)) return;

	const ENF_PlayerPawnState State = ViewerRespawn.PawnState;
	if (State != ENF_PlayerPawnState::RespawnPending && State != ENF_PlayerPawnState::Eliminated)
	{
		SetCanCycleOpponents(false);
		if (bWasDeadViewer && State == ENF_PlayerPawnState::Active && IsValid(Controller->GetPawn()))
		{
			SetCameraTarget(Controller, Controller->GetPawn());
			bWasDeadViewer = false;
		}
		return;
	}
	bWasDeadViewer = true;

	const ANF_PlayerState* Teammate = nullptr;
	for (APlayerState* Entry : GameState->PlayerArray)
	{
		const ANF_PlayerState* Candidate = Cast<ANF_PlayerState>(Entry);
		if (IsValid(Candidate) && Candidate != Viewer && Viewer->NF_TeamID > 0 && Candidate->NF_TeamID == Viewer->NF_TeamID)
		{
			Teammate = Candidate;
			break;
		}
	}

	if (APawn* TeamPawn = GetAlivePawn(GameState, Teammate))
	{
		SetCanCycleOpponents(false);
		SetCameraTarget(Controller, TeamPawn);
		return;
	}

	FNF_PlayerRespawnState TeamRespawn;
	if (State != ENF_PlayerPawnState::Eliminated || !IsValid(Teammate)
		|| !GameState->GetPlayerRespawnState(Teammate, TeamRespawn)
		|| TeamRespawn.PawnState != ENF_PlayerPawnState::Eliminated)
	{
		SetCanCycleOpponents(false);
		SetCameraTarget(Controller, Controller->GetPawn());
		return;
	}

	TArray<ANF_PlayerState*> Opponents;
	for (APlayerState* Entry : GameState->PlayerArray)
	{
		ANF_PlayerState* Candidate = Cast<ANF_PlayerState>(Entry);
		if (IsValid(Candidate) && Candidate->NF_TeamID > 0 && Candidate->NF_TeamID != Viewer->NF_TeamID
			&& IsValid(GetAlivePawn(GameState, Candidate)))
		{
			Opponents.Add(Candidate);
		}
	}

	SetCanCycleOpponents(Opponents.Num() > 1);
	if (Opponents.IsEmpty())
	{
		SetCameraTarget(Controller, Controller->GetPawn());
		return;
	}

	Opponents.Sort([](const ANF_PlayerState& Left, const ANF_PlayerState& Right)
	{
		if (Left.NF_TeamID != Right.NF_TeamID)
		{
			return Left.NF_TeamID < Right.NF_TeamID;
		}
		return Left.GetPlayerId() < Right.GetPlayerId();
	});

	const AActor* CurrentTarget = Controller->GetViewTarget();
	int32 Index = Opponents.IndexOfByPredicate([CurrentTarget](const ANF_PlayerState* Candidate)
	{
		return Candidate->GetPawn() == CurrentTarget;
	});

	if (Index == INDEX_NONE)
	{
		Index = 0;
	}
	else if (bRequestNext)
	{
		Index = (Index + 1) % Opponents.Num();
	}

	SetCameraTarget(Controller, Opponents[Index]->GetPawn());
}

void UNF_TeamSpectatorComponent::BindSpectatorInput(UEnhancedInputComponent* EnhancedInput)
{
	if (IsValid(EnhancedInput) && IsValid(NextSpectatorAction))
	{
		EnhancedInput->BindAction(NextSpectatorAction, ETriggerEvent::Started,this, &ThisClass::HandleNextSpectatorInput);
		ApplyLocalInputContext();
	}
}

void UNF_TeamSpectatorComponent::SetCanCycleOpponents(bool bEnabled)
{
	if (bCanCycleOpponents != bEnabled)
	{
		bCanCycleOpponents = bEnabled;
		GetOwner()->ForceNetUpdate();
		ApplyLocalInputContext();
	}
}

void UNF_TeamSpectatorComponent::OnRep_CanCycleOpponents()
{
	ApplyLocalInputContext();
}

void UNF_TeamSpectatorComponent::ApplyLocalInputContext()
{
	const APlayerController* Controller = Cast<APlayerController>(GetOwner());
	if (!IsValid(Controller) || !Controller->IsLocalController() || !IsValid(SpectatorMappingContext)) return;

	UEnhancedInputLocalPlayerSubsystem* Subsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer());
	if (!IsValid(Subsystem)) return;

	if (bCanCycleOpponents)
	{
		if (!Subsystem->HasMappingContext(SpectatorMappingContext))
		{
			Subsystem->AddMappingContext(SpectatorMappingContext, 100);
		}
	}
	else
	{
		Subsystem->RemoveMappingContext(SpectatorMappingContext);
	}
}

void UNF_TeamSpectatorComponent::HandleNextSpectatorInput()
{
	if (bCanCycleOpponents)
	{
		ServerRequestNextSpectator();
	}
}

void UNF_TeamSpectatorComponent::ServerRequestNextSpectator_Implementation()
{
	if (bCanCycleOpponents)
	{
		UpdateSpectatorView(true);
	}
}
