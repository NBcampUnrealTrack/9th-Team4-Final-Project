#include "NF_TeamSpectatorComponent.h"

#include "Core/Gamemodes/NF_GameMode.h"
#include "Core/Gamemodes/NF_GameState.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Player/Character/Component/NF_PlayerLifeComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Net/UnrealNetwork.h"
#include "Player/State/NF_PlayerState.h"
#include "TimerManager.h"
#include "Camera/PlayerCameraManager.h"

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

	// [SpectatorDebug] 클라이언트 화면 기준 카메라 대상과 팀원 위치를 1초마다 기록한다.
	if (IsValid(Controller) && Controller->IsLocalController())
	{
		GetWorld()->GetTimerManager().SetTimer(
			ClientDebugTimer, this, &ThisClass::LogClientSpectatorDebug, 1.0f, true);
	}
}

void UNF_TeamSpectatorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimer);
		World->GetTimerManager().ClearTimer(ClientDebugTimer);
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
		LogServerSpectatorDebug(TEXT("팀원 관전"), Viewer, static_cast<int32>(State), Teammate, GameState);
		SetCanCycleOpponents(false);
		SetCameraTarget(Controller, TeamPawn);
		return;
	}

	const ANF_GameMode* GameMode = GetWorld()->GetAuthGameMode<ANF_GameMode>();
	const bool bIsDuel = IsValid(GameMode) && GameMode->GetMatchDefinition().TeamCount == 2
		&& GameMode->GetMatchDefinition().PlayersPerTeam == 1;

	FNF_PlayerRespawnState TeamRespawn;
	const bool bCanWatchOpponents = State == ENF_PlayerPawnState::Eliminated
		&& (bIsDuel || (IsValid(Teammate) && GameState->GetPlayerRespawnState(Teammate, TeamRespawn)
			&& TeamRespawn.PawnState == ENF_PlayerPawnState::Eliminated));
	if (!bCanWatchOpponents)
	{
		LogServerSpectatorDebug(TEXT("팀원 조건 불충족 -> 자기 Pawn으로 복귀"), Viewer, static_cast<int32>(State), Teammate, GameState);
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

	LogServerSpectatorDebug(FString::Printf(TEXT("상대 팀 관전 후보=%d"), Opponents.Num()), Viewer, static_cast<int32>(State), Teammate, GameState);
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

void UNF_TeamSpectatorComponent::LogServerSpectatorDebug(const FString& Branch, const ANF_PlayerState* Viewer,
	const int32 ViewerState, const ANF_PlayerState* Teammate, const ANF_GameState* GameState)
{
	int32 TeamPawnState = -1;
	FString TeamPawnName = TEXT("None");
	FString TeamPawnLocation = TEXT("-");
	int32 TeamLifeState = -1;

	if (IsValid(Teammate))
	{
		FNF_PlayerRespawnState TeamRespawn;
		if (GameState->GetPlayerRespawnState(Teammate, TeamRespawn))
		{
			TeamPawnState = static_cast<int32>(TeamRespawn.PawnState);
		}

		if (const APawn* TeamPawn = Teammate->GetPawn())
		{
			TeamPawnName = TeamPawn->GetName();
			TeamPawnLocation = TeamPawn->GetActorLocation().ToCompactString();
			if (const UNF_PlayerLifeComponent* Life = TeamPawn->FindComponentByClass<UNF_PlayerLifeComponent>())
			{
				TeamLifeState = static_cast<int32>(Life->GetLifeState());
			}
		}
	}

	FString ViewTargetName = TEXT("None");
	if (const APlayerController* Controller = Cast<APlayerController>(GetOwner()))
	{
		ViewTargetName = GetNameSafe(Controller->GetViewTarget());
	}

	// 같은 상태가 반복되면 남기지 않는다(위치는 비교에서 제외).
	const FString Key = FString::Printf(TEXT("%s|%d|%d|%s|%d|%s"),
		*Branch, ViewerState, TeamPawnState, *TeamPawnName, TeamLifeState, *ViewTargetName);
	if (Key == LastServerDebugMessage) return;
	LastServerDebugMessage = Key;

	UE_LOG(LogTemp, Warning,
		TEXT("[SpectatorDebug][Server] %s | Viewer=%s ViewerPawnState=%d | Teammate=%s TeamPawnState=%d TeamPawn=%s TeamLife=%d TeamLoc=%s | ViewTarget=%s"),
		*Branch, *GetNameSafe(Viewer), ViewerState, *GetNameSafe(Teammate), TeamPawnState,
		*TeamPawnName, TeamLifeState, *TeamPawnLocation, *ViewTargetName);
}

void UNF_TeamSpectatorComponent::LogClientSpectatorDebug()
{
	const APlayerController* Controller = Cast<APlayerController>(GetOwner());
	const ANF_GameState* GameState = GetWorld()->GetGameState<ANF_GameState>();
	if (!IsValid(Controller) || !IsValid(GameState)) return;

	const ANF_PlayerState* Viewer = Controller->GetPlayerState<ANF_PlayerState>();
	FNF_PlayerRespawnState ViewerRespawn;
	if (!IsValid(Viewer) || !GameState->GetPlayerRespawnState(Viewer, ViewerRespawn)) return;

	// 관전 중(리스폰 대기/탈락)일 때만 기록한다.
	if (ViewerRespawn.PawnState != ENF_PlayerPawnState::RespawnPending
		&& ViewerRespawn.PawnState != ENF_PlayerPawnState::Eliminated) return;

	const AActor* ViewTarget = Controller->GetViewTarget();
	FString ViewTargetLocation = TEXT("-");
	if (IsValid(ViewTarget))
	{
		ViewTargetLocation = ViewTarget->GetActorLocation().ToCompactString();
	}

	FString CameraLocation = TEXT("-");
	if (IsValid(Controller->PlayerCameraManager))
	{
		CameraLocation = Controller->PlayerCameraManager->GetCameraLocation().ToCompactString();
	}

	FString TeamPawnName = TEXT("None");
	FString TeamPawnLocation = TEXT("-");
	for (APlayerState* Entry : GameState->PlayerArray)
	{
		const ANF_PlayerState* Candidate = Cast<ANF_PlayerState>(Entry);
		if (IsValid(Candidate) && Candidate != Viewer && Viewer->NF_TeamID > 0 && Candidate->NF_TeamID == Viewer->NF_TeamID)
		{
			if (const APawn* TeamPawn = Candidate->GetPawn())
			{
				TeamPawnName = TeamPawn->GetName();
				TeamPawnLocation = TeamPawn->GetActorLocation().ToCompactString();
			}
			break;
		}
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[SpectatorDebug][Client] ViewTarget=%s ViewTargetLoc=%s CameraLoc=%s | TeamPawn=%s TeamLoc=%s"),
		*GetNameSafe(ViewTarget), *ViewTargetLocation, *CameraLocation, *TeamPawnName, *TeamPawnLocation);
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
