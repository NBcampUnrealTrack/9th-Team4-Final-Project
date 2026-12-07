#include "Core/Match/NF_LocalMatchLobbyGameMode.h"

#include "Core/Match/NF_LocalMatchRules.h"
#include "Core/Match/NF_MatchmakingSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "Project_NF.h"
#include "TimerManager.h"
#include "UI/Widget/Lobby/NF_MatchmakingWidget.h"

void ANF_LocalMatchLobbyGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_LocalMatchLobbyGameState, QueuedCount);
	DOREPLIFETIME(ANF_LocalMatchLobbyGameState, MatchMapPackageName);
}

void ANF_LocalMatchLobbyGameState::SetMatchMapPackageName(const FString& PackageName)
{
	if (!HasAuthority()) return;
	MatchMapPackageName = PackageName;
	ForceNetUpdate();
	OnRep_QueuedCount();
}

void ANF_LocalMatchLobbyGameState::SetQueueCount(int32 Count)
{
	if (!HasAuthority()) return;
	QueuedCount = Count;
	ForceNetUpdate();
	OnRep_QueuedCount();
}

void ANF_LocalMatchLobbyGameState::OnRep_QueuedCount()
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (ANF_LocalMatchLobbyPlayerController* Controller = Cast<ANF_LocalMatchLobbyPlayerController>(It->Get()))
		{
			Controller->SyncLocalQueue();
		}
	}
}

void ANF_LocalMatchLobbyPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController()) return;
	MatchWidget = CreateWidget<UNF_MatchmakingWidget>(this, UNF_MatchmakingWidget::ResolveWidgetClass());
	if (MatchWidget)
	{
		MatchWidget->AddToViewport();
		bShowMouseCursor = true;
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(MatchWidget->TakeWidget());
		SetInputMode(InputMode);
	}
	SyncLocalQueue();
}

void ANF_LocalMatchLobbyPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(MatchWidget)) MatchWidget->RemoveFromParent();
	MatchWidget = nullptr;
	Super::EndPlay(EndPlayReason);
}

void ANF_LocalMatchLobbyPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ANF_LocalMatchLobbyPlayerController, bQueued, COND_OwnerOnly);
}

void ANF_LocalMatchLobbyPlayerController::ServerSetQueued_Implementation(bool bInQueue)
{
	if (ANF_LocalMatchLobbyGameMode* Mode = GetWorld()->GetAuthGameMode<ANF_LocalMatchLobbyGameMode>())
	{
		Mode->SetPlayerQueued(this, bInQueue);
	}
}

void ANF_LocalMatchLobbyPlayerController::SetQueuedOnServer(bool bInQueue)
{
	if (!HasAuthority()) return;
	bQueued = bInQueue;
	ForceNetUpdate();
	OnRep_Queued();
}

void ANF_LocalMatchLobbyPlayerController::OnRep_Queued()
{
	SyncLocalQueue();
}

void ANF_LocalMatchLobbyPlayerController::SyncLocalQueue()
{
	if (!IsLocalController()) return;
	const ANF_LocalMatchLobbyGameState* State = GetWorld()->GetGameState<ANF_LocalMatchLobbyGameState>();
	if (UGameInstance* Instance = GetGameInstance())
	{
		if (UNF_MatchmakingSubsystem* Match = Instance->GetSubsystem<UNF_MatchmakingSubsystem>())
		{
			Match->UpdateLocalLobbyState(bQueued, State ? State->GetQueueCount() : 0,
				State ? State->GetMatchMapPackageName() : FString());
		}
	}
}

ANF_LocalMatchLobbyGameMode::ANF_LocalMatchLobbyGameMode()
{
	GameStateClass = ANF_LocalMatchLobbyGameState::StaticClass();
	PlayerControllerClass = ANF_LocalMatchLobbyPlayerController::StaticClass();
	bUseSeamlessTravel = false;
	MatchMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(NF_LocalMatchRules::DefaultMatchMapObjectPath));
	MatchGameModeClass = TSoftClassPtr<AGameModeBase>(FSoftObjectPath(NF_LocalMatchRules::DefaultMatchGameModeClassPath));
}

void ANF_LocalMatchLobbyGameMode::InitGameState()
{
	Super::InitGameState();
	if (ANF_LocalMatchLobbyGameState* State = GetGameState<ANF_LocalMatchLobbyGameState>())
	{
		State->SetMatchMapPackageName(ResolveMatchMapPackageName());
	}
}

FString ANF_LocalMatchLobbyGameMode::ResolveMatchMapPackageName() const
{
	const FString DefaultPackage = NF_LocalMatchRules::DefaultMatchMapPackage;
	if (MatchMap.IsNull())
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[LocalMatch] MatchMap is empty on %s. Falling back to %s."),
			*GetClass()->GetName(), *DefaultPackage);
		return DefaultPackage;
	}

	const FString PackageName = MatchMap.ToSoftObjectPath().GetLongPackageName();
	if (PackageName.IsEmpty() || !FPackageName::DoesPackageExist(PackageName))
	{
		UE_LOG(LogProject_NF, Warning,
			TEXT("[LocalMatch] MatchMap '%s' does not exist (missing asset or not cooked into this build). Falling back to %s."),
			*MatchMap.ToString(), *DefaultPackage);
		return DefaultPackage;
	}
	return PackageName;
}

FString ANF_LocalMatchLobbyGameMode::BuildTravelURL() const
{
	FString URL = ResolveMatchMapPackageName() + TEXT("?listen");
	if (MatchGameModeClass.IsNull())
	{
		return URL;
	}

	const FSoftObjectPath ClassPath = MatchGameModeClass.ToSoftObjectPath();
	const FString ClassPackage = ClassPath.GetLongPackageName();
	// Native classes live in /Script packages, which are not on disk.
	if (!ClassPackage.StartsWith(TEXT("/Script/")) && !FPackageName::DoesPackageExist(ClassPackage))
	{
		UE_LOG(LogProject_NF, Warning,
			TEXT("[LocalMatch] MatchGameModeClass '%s' does not exist. Travelling without ?game= (map default GameMode)."),
			*ClassPath.ToString());
		return URL;
	}
	return URL + TEXT("?game=") + ClassPath.ToString();
}

void ANF_LocalMatchLobbyGameMode::PreLogin(const FString& Options, const FString& Address,
	const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (ErrorMessage.IsEmpty() && (bStarting || GetNumPlayers() >= NF_LocalMatchRules::PlayerCount))
	{
		ErrorMessage = TEXT("Local match is full");
	}
}

void ANF_LocalMatchLobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
}

void ANF_LocalMatchLobbyGameMode::SetPlayerQueued(ANF_LocalMatchLobbyPlayerController* Player, bool bInQueue)
{
	if (!IsValid(Player) || bStarting || Player->GetWorld() != GetWorld()) return;
	if (bInQueue) QueuedPlayers.Add(Player);
	else QueuedPlayers.Remove(Player);
	Player->SetQueuedOnServer(bInQueue);
	UpdateQueueCount();
	if (QueuedPlayers.Num() == NF_LocalMatchRules::PlayerCount)
	{
		GetWorldTimerManager().SetTimer(StartTimer, this, &ThisClass::StartMatchIfReady, 1.0f, false);
	}
	else GetWorldTimerManager().ClearTimer(StartTimer);
}

void ANF_LocalMatchLobbyGameMode::UpdateQueueCount()
{
	if (ANF_LocalMatchLobbyGameState* State = GetGameState<ANF_LocalMatchLobbyGameState>())
	{
		State->SetQueueCount(QueuedPlayers.Num());
	}
}

void ANF_LocalMatchLobbyGameMode::Logout(AController* Exiting)
{
	if (ANF_LocalMatchLobbyPlayerController* Player = Cast<ANF_LocalMatchLobbyPlayerController>(Exiting))
	{
		QueuedPlayers.Remove(Player);
		UpdateQueueCount();
	}
	Super::Logout(Exiting);
	if (!bStarting) GetWorldTimerManager().ClearTimer(StartTimer);
}

void ANF_LocalMatchLobbyGameMode::StartMatchIfReady()
{
	if (bStarting || QueuedPlayers.Num() != NF_LocalMatchRules::PlayerCount || GetNumPlayers() != NF_LocalMatchRules::PlayerCount) return;
	bStarting = true;
	const FString Destination = BuildTravelURL();
	UE_LOG(LogProject_NF, Display, TEXT("[LocalMatch] Queue full. ServerTravel to %s"), *Destination);
	if (!GetWorld()->ServerTravel(Destination))
	{
		bStarting = false;
		UE_LOG(LogProject_NF, Error, TEXT("[LocalMatch] Could not travel to %s."), *Destination);
	}
}
