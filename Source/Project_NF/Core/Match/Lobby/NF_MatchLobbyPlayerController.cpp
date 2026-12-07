// Copyright Epic Games, Inc. All Rights Reserved.

#include "NF_MatchLobbyPlayerController.h"

#include "Components/InputComponent.h"
#include "Core/Lobby/NF_LobbyCameraDirector.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "Core/Match/NF_DedicatedMatchSubsystem.h"
#include "Core/Match/NF_MatchmakingSubsystem.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "UI/System/NF_UIManagerSubsystem.h"
#include "UI/Widget/Lobby/NF_MatchmakingWidget.h"
#include "UI/Widget/Lobby/NF_LobbyStartMatchWidget.h"
#include "UI/Widget/Setting/NF_OptionsWidget.h"
#include "UI/Widget/Setting/NF_TrinketCustomizeWidget.h"
#include "Project_NF.h"
#include "Widgets/Input/SVirtualJoystick.h"

namespace
{
	/** 매칭이 잡혀 서버로 넘어가는 단계. 이때는 옵션창을 열지 않고, 열려 있으면 닫는다. */
	bool IsMatchFoundState(const ENFMatchState State)
	{
		return State == ENFMatchState::ServerPreparing || State == ENFMatchState::ServerConnecting
			|| State == ENFMatchState::InProgress;
	}
}

void ANF_MatchLobbyPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SubmitPendingMatchTeamsToServer();

	if (IsLocalPlayerController())
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UNF_MatchmakingSubsystem* Match = GI->GetSubsystem<UNF_MatchmakingSubsystem>())
			{
				Match->OnMatchStateChanged.AddUniqueDynamic(this, &ThisClass::HandleMatchStateChanged);
			}
		}
	}

	if (ShouldUseTouchControls() && IsLocalPlayerController())
	{
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);
		if (MobileControlsWidget)
		{
			MobileControlsWidget->AddToPlayerScreen(0);
		}
		else
		{
			UE_LOG(LogProject_NF, Error, TEXT("Could not spawn mobile controls widget."));
		}
	}

	// 로비 연출 카메라가 있는 레벨(L_Lobby)에서는 연출이 끝나고 매칭 시작 버튼을 눌렀을 때 띄운다.
	if (IsLocalPlayerController() && !TActorIterator<ANF_LobbyCameraDirector>(GetWorld()))
	{
		ShowMatchmakingScreen();
	}
}

UNF_MatchmakingWidget* ANF_MatchLobbyPlayerController::ShowMatchmakingScreen()
{
	if (!IsLocalPlayerController())
	{
		return nullptr;
	}
	// UI 매니저는 화면을 자기 레이어(Overlay)의 자식으로 붙이므로 부모 유무로 표시 여부를 본다.
	if (IsValid(MatchmakingWidget) && MatchmakingWidget->GetParent())
	{
		return MatchmakingWidget;
	}

	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UNF_UIManagerSubsystem* UIManager = IsValid(LocalPlayer)
		? LocalPlayer->GetSubsystem<UNF_UIManagerSubsystem>() : nullptr;
	if (IsValid(UIManager))
	{
		MatchmakingWidget = Cast<UNF_MatchmakingWidget>(
			UIManager->PushScreen(
				UNF_MatchmakingWidget::ResolveWidgetClass(),
				ENF_ScreenInputMode::GameAndUI));
	}
	return MatchmakingWidget;
}

void ANF_MatchLobbyPlayerController::PostNetInit()
{
	Super::PostNetInit();
	SubmitPendingMatchTeamsToServer();
}

bool ANF_MatchLobbyPlayerController::SubmitPendingMatchTeamsToServer()
{
	if (!IsLocalController() || !GetWorld() || GetWorld()->GetNetMode() != NM_Client)
	{
		return false;
	}

	UGameInstance* GameInstance = GetGameInstance();
	UNF_MatchmakingSubsystem* MatchmakingSubsystem = GameInstance
		? GameInstance->GetSubsystem<UNF_MatchmakingSubsystem>() : nullptr;
	TArray<FNFMatchTeamAssignment> Teams;
	const FString LocalPlayerId = MatchmakingSubsystem ? MatchmakingSubsystem->GetLocalMatchPlayerId() : FString();
	if (!MatchmakingSubsystem || !MatchmakingSubsystem->HasDedicatedServerAllocation()
		|| LocalPlayerId.IsEmpty() || !MatchmakingSubsystem->GetPendingMatchTeams(Teams))
	{
		return false;
	}

	ServerSubmitMatchTeams(LocalPlayerId, Teams);
	return true;
}

void ANF_MatchLobbyPlayerController::ServerSubmitMatchTeams_Implementation(
	const FString& ClaimedPlayerId, const TArray<FNFMatchTeamAssignment>& Teams)
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UNF_DedicatedMatchSubsystem* MatchSubsystem = GameInstance->GetSubsystem<UNF_DedicatedMatchSubsystem>())
		{
			MatchSubsystem->SubmitTeamAssignments(this, ClaimedPlayerId, Teams);
		}
	}
}

void ANF_MatchLobbyPlayerController::ClientHandleMatchAborted_Implementation(const FString& Reason)
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UNF_MatchmakingSubsystem* MatchmakingSubsystem = GameInstance->GetSubsystem<UNF_MatchmakingSubsystem>())
		{
			MatchmakingSubsystem->HandleDedicatedMatchAborted(Reason);
		}
	}
}

void ANF_MatchLobbyPlayerController::ClientHandleMatchCompleted_Implementation(const FNF_MatchResult& Result)
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UNF_MatchmakingSubsystem* Match = GI->GetSubsystem<UNF_MatchmakingSubsystem>())
		{
			if (!Match->RequestReturnToMatchmaking(Result))
			{
				UE_LOG(LogProject_NF, Error, TEXT("Match result return request was rejected."));
			}
		}
	}
}

void ANF_MatchLobbyPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (IsLocalController() && InputComponent && GetLocalPlayer())
	{
		if (auto* UI = GetLocalPlayer()->GetSubsystem<UNF_UIManagerSubsystem>())
		{
			InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ThisClass::OpenOptions);
		}
	}

	if (!IsLocalPlayerController())
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
		{
			Subsystem->AddMappingContext(CurrentContext, 0);
		}

		if (!ShouldUseTouchControls())
		{
			for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}
		}
	}
}

bool ANF_MatchLobbyPlayerController::ShouldUseTouchControls() const
{
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void ANF_MatchLobbyPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UNF_MatchmakingSubsystem* Match = GI->GetSubsystem<UNF_MatchmakingSubsystem>())
		{
			Match->OnMatchStateChanged.RemoveDynamic(this, &ThisClass::HandleMatchStateChanged);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ANF_MatchLobbyPlayerController::HandleMatchStateChanged(const ENFMatchState NewState)
{
	if (IsMatchFoundState(NewState))
	{
		CloseOptionsIfOpen();
	}
}

bool ANF_MatchLobbyPlayerController::CloseOptionsIfOpen()
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UNF_UIManagerSubsystem* UI = LocalPlayer ? LocalPlayer->GetSubsystem<UNF_UIManagerSubsystem>() : nullptr;
	if (!UI) return false;
	if (UNF_OptionsWidget* Options = Cast<UNF_OptionsWidget>(UI->GetTopInteractiveWidget()))
	{
		Options->Close();
		return true;
	}
	return false;
}

bool ANF_MatchLobbyPlayerController::CanOpenOptions() const
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UNF_UIManagerSubsystem* UI = LocalPlayer ? LocalPlayer->GetSubsystem<UNF_UIManagerSubsystem>() : nullptr;
	if (!UI) return false;

	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UNF_MatchmakingSubsystem* Match = GI->GetSubsystem<UNF_MatchmakingSubsystem>())
		{
			if (IsMatchFoundState(Match->GetMatchState())) return false;
		}
	}

	// 로비 연출 중이거나 로딩 화면이 떠 있으면 맨 위가 로비 화면이 아니다.
	const UUserWidget* Top = UI->GetTopInteractiveWidget();
	return IsValid(Top) && (Top->IsA<UNF_LobbyStartMatchWidget>() || Top->IsA<UNF_MatchmakingWidget>()
		|| Top->IsA<UNF_TrinketCustomizeWidget>());
}

void ANF_MatchLobbyPlayerController::OpenOptions()
{
	if (!IsLocalController() || !GetLocalPlayer()) return;
	// 옵션창에 포커스가 없을 때 누른 ESC도 닫기로 처리한다(토글).
	if (CloseOptionsIfOpen()) return;
	if (!CanOpenOptions()) return;
	if (!OptionsWidgetClass || OptionsWidgetClass->HasAnyClassFlags(CLASS_Abstract))
	{
		UE_LOG(LogTemp, Warning, TEXT("Assign the options WBP to OptionsWidgetClass on the PlayerController defaults."));
		return;
	}
	if (auto* UI = GetLocalPlayer()->GetSubsystem<UNF_UIManagerSubsystem>())
	{
		UI->PushModal(OptionsWidgetClass);
	}
}
