
#include "NF_PlayerController.h"

#include "AbilitySystemComponent.h"
#include "Core/Match/NF_MatchmakingSubsystem.h"
#include "Engine/GameInstance.h"


#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Input/MotionMatchingInputLibrary.h"
#include "Net/UnrealNetwork.h"
#include "Player/Character/NF_Player.h"
#include "Player/System/NF_PlayerActionDelegateSubsystem.h"
#include "Player/Data/DataAsset/NF_PlayerControllerDataAsset.h"
#include "TimerManager.h"
#include "Component/MotionMatchingComponent.h"
#include "Core/Gamemodes/NF_GameState.h"
#include "Core/Match/NF_DedicatedMatchSubsystem.h"
#include "Common/Data/Enum/NF_MatchPhase.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Core/Settings/Sensitivity/NF_SensitivitySettingsSubsystem.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Player/Controller/Component/NF_MatchResultPresenterComponent.h"
#include "Player/Controller/Component/NF_TeamSpectatorComponent.h"
#include "Player/State/NF_PlayerState.h"
#include "Player/Controller/Component/NF_EnemyStatusDisplayComponent.h"
#include "Player/Controller/Component/NF_EnemyStatusWidgetComponent.h"
#include "UI/System/NF_UIManagerSubsystem.h"
#include "UI/System/NF_ViewModelSubsystem.h"
#include "UI/Widget/HUD/NF_GameHUDWidget.h"
#include "UI/Widget/Scoreboard/NF_ScoreboardWidget.h"


ANF_PlayerController::ANF_PlayerController()
{
	NF_MatchResultPresenterComponent = CreateDefaultSubobject<UNF_MatchResultPresenterComponent>("NF_MatchResultPresenterComponent");
	
	NF_EnemyStatusDisplayComponent = CreateDefaultSubobject<UNF_EnemyStatusDisplayComponent>("NF_EnemyStatusDisplayComponent");
	NF_EnemyStatusWidgetComponent = CreateDefaultSubobject<UNF_EnemyStatusWidgetComponent>("NF_EnemyStatusWidgetComponent");
	
	TeamSpectatorComponent = CreateDefaultSubobject<UNF_TeamSpectatorComponent>(TEXT("TeamSpectatorComponent"));
}


void ANF_PlayerController::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	DOREPLIFETIME(ThisClass, CurrentBuildShopType);
}

void ANF_PlayerController::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	RefreshViewModel();
}


void ANF_PlayerController::AcknowledgePossession(class APawn* P)
{
	Super::AcknowledgePossession(P);
	
	if (IsLocalController() == true)
	{
		RefreshViewModel();
		
		if (IsValid(P) == false) return;
		
		auto* MotionMatchingComponent = P->FindComponentByClass<UMotionMatchingComponent>();
		if (IsValid(MotionMatchingComponent) == false) return;
		
		MotionMatchingComponent->SetSprintToggle(bIsSprintToggle_PC);
		MotionMatchingComponent->SetWalkToggle(bIsWalkToggle_PC);
		MotionMatchingComponent->SetCrouchToggle(bIsCrouchToggle_PC);
	}
}


void ANF_PlayerController::BeginPlay()
{
	Super::BeginPlay();
	
	ConfigDataAsset();
	ConfigBindDelegate();
	InputConfig();
	RefreshMiniMap();
	CreateGameHUD();
	
	MatchingTimer();
}


void ANF_PlayerController::ConfigDataAsset()
{
	checkf(IsValid(NF_PlayerControllerDataAsset) == true, TEXT("[PlayerController]의 [NF_PlayerControllerDataAsset]가 삽입되지않았습니다."));
	checkf(IsValid(NF_PlayerControllerDataAsset->GameHUDClass) == true, TEXT("[NF_PlayerControllerDataAsset]의 [GameHUDClass]가 삽입되지않았습니다."));
	checkf(IsValid(NF_PlayerControllerDataAsset->OptionsWidgetClass) == true, TEXT("[NF_PlayerControllerDataAsset]의 [OptionsWidgetClass]가 삽입되지않았습니다."));
	
	MouseSensitive = NF_PlayerControllerDataAsset->MouseSensitive;
	SR_ZoomSensitive = NF_PlayerControllerDataAsset->SR_ZoomSensitive;
}


void ANF_PlayerController::OnToggleZoomChanged(bool bNewIsToggleZoom)
{
	if (IsLocalController() == true)
	{
		bIsToggleZoom_PC = bNewIsToggleZoom;
	}
}


void ANF_PlayerController::InputConfig()
{
	if (NF_PlayerControllerDataAsset == nullptr) return;
	
	if (IsLocalController() == true)
	{
		auto* EILPS = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(this->GetLocalPlayer());
		if (IsValid(EILPS) == false) return;
		
		EILPS->AddMappingContext(NF_PlayerControllerDataAsset->NF_PlayerIMC, 0);
	}
}


void ANF_PlayerController::ConfigBindDelegate()
{
	NF_BINDING_FUNCTION_TO_PLAYER_DELEGATE(OnInteractBuildShop, OnInteractBuildShop);
	
	NF_BINDING_FUNCTION_TO_PLAYER_DELEGATE(OnInputModeChanged, OnChangedToggleOption)
}


void ANF_PlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UMotionMatchingInputLibrary::BindMotionMatchingInput(this, MotionMatchingInputDataAsset);
	
	BindInputButton();
	BindTeamSpectatorFunction();
}

void ANF_PlayerController::AddYawInput(float Val)
{
	Super::AddYawInput(Val * GetMouseSensitive());
}

void ANF_PlayerController::AddPitchInput(float Val)
{
	Super::AddPitchInput(Val * GetMouseSensitive());
}


float ANF_PlayerController::GetMouseSensitive()
{
	float DefaultMouseSensitive = 1.0f;
	
	if (IsValid(NF_PlayerControllerDataAsset) == false) return DefaultMouseSensitive;
	
	auto* NF_PlayerState = GetPlayerState<ANF_PlayerState>();
	if (IsValid(NF_PlayerState) == false) return DefaultMouseSensitive;
	
	const UNF_SensitivitySettingsSubsystem* SensitivitySettings = UNF_SensitivitySettingsSubsystem::Get(this);
	
	UAbilitySystemComponent* ASC = NF_PlayerState->GetAbilitySystemComponent();
	if (ASC == nullptr) return DefaultMouseSensitive;
	
	if (ASC->HasMatchingGameplayTag(NFTag_Player::State_Snipe_ZoomIn) == true)
	{
		float ZoomSensitive = SR_ZoomSensitive;
		
		if (IsValid(SensitivitySettings) == true)
		{
			ZoomSensitive = SensitivitySettings->GetZoomSensitivity(SR_ZoomSensitive);
		}
		
		return FMath::Clamp(ZoomSensitive, 0.1f, 1.0f);
	}
	
	float CurrentMouseSensitive = MouseSensitive;
	
	if (IsValid(SensitivitySettings) == true)
	{
		CurrentMouseSensitive = SensitivitySettings->GetMouseSensitivity(MouseSensitive);
	}
	
	return FMath::Clamp(CurrentMouseSensitive, 0.1f, 10.0f);
}


void ANF_PlayerController::BindInputButton()
{
	if (NF_PlayerControllerDataAsset == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("[NF_PlayerInputDataAsset]이 유효하지않아, Key바인딩이 무시됩니다."));
		return;
	}
	
	auto* EIC = Cast<UEnhancedInputComponent>(InputComponent);
	if (IsValid(EIC) == false) return;
	
	//Test
	EIC->BindAction(NF_PlayerControllerDataAsset->ZoomToggleSettingButton, ETriggerEvent::Started, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::ToggleSettingButton);
	
	/*EIC->BindAction(NF_PlayerControllerDataAsset->TestVisualMesh_Next_Button, ETriggerEvent::Started, this,
	&ThisClass::TryAction, ENF_PlayerActionType::TestMeshSwap_Next);
	EIC->BindAction(NF_PlayerControllerDataAsset->TestVisualMesh_Pre_Button, ETriggerEvent::Started, this,
		&ThisClass::TryAction, ENF_PlayerActionType::TestMeshSwap_Pre);*/
	
	
	//Attack
	EIC->BindAction(NF_PlayerControllerDataAsset->MeleeAttack, ETriggerEvent::Started, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::MeleeAttack);
	EIC->BindAction(NF_PlayerControllerDataAsset->FireButton, ETriggerEvent::Started, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::Fire);
	EIC->BindAction(NF_PlayerControllerDataAsset->FireButton, ETriggerEvent::Completed, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::StopFire);
	EIC->BindAction(NF_PlayerControllerDataAsset->FireButton, ETriggerEvent::Canceled, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::StopFire);
	EIC->BindAction(NF_PlayerControllerDataAsset->ReloadButton, ETriggerEvent::Started, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::Reload);
	
	
	//Zoom
	EIC->BindAction(NF_PlayerControllerDataAsset->ZoomButton, ETriggerEvent::Started, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::ZoomIn);
	EIC->BindAction(NF_PlayerControllerDataAsset->ZoomButton, ETriggerEvent::Completed, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::ZoomOut);
	EIC->BindAction(NF_PlayerControllerDataAsset->ZoomButton, ETriggerEvent::Canceled, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::ZoomOut);
		
	
	//Skill
	EIC->BindAction(NF_PlayerControllerDataAsset->SkillButton_A, ETriggerEvent::Started, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::SkillA);
	
	EIC->BindAction(NF_PlayerControllerDataAsset->SkillButton_B, ETriggerEvent::Started, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::SkillB);
	
	EIC->BindAction(NF_PlayerControllerDataAsset->SkillButton_C, ETriggerEvent::Started, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::SkillC);
	
	
	//상호작용
	EIC->BindAction(NF_PlayerControllerDataAsset->InteractButton, ETriggerEvent::Started, this,
		&ThisClass::TryAction, ENF_PlayerActionType::Interaction);
	EIC->BindAction(NF_PlayerControllerDataAsset->UseItemButton, ETriggerEvent::Started, this,
		&ThisClass::TryAction, ENF_PlayerActionType::UseItem);
	EIC->BindAction(NF_PlayerControllerDataAsset->OpenOptionButton, ETriggerEvent::Started, this,
		&ThisClass::TryAction, ENF_PlayerActionType::OpenOption);
	EIC->BindAction(NF_PlayerControllerDataAsset->PingButton, ETriggerEvent::Started, this,
		&ThisClass::TryAction, ENF_PlayerActionType::Ping);
	
	
	//스코어보드
	EIC->BindAction(NF_PlayerControllerDataAsset->ScoreboardButton, ETriggerEvent::Started, this, 
	&ThisClass::TryAction, ENF_PlayerActionType::ScoreboardOn);
	EIC->BindAction(NF_PlayerControllerDataAsset->ScoreboardButton, ETriggerEvent::Completed, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::ScoreBoardOff);
	EIC->BindAction(NF_PlayerControllerDataAsset->ScoreboardButton, ETriggerEvent::Canceled, this, 
		&ThisClass::TryAction, ENF_PlayerActionType::ScoreBoardOff);
}


#pragma region TryAction
void ANF_PlayerController::TryAction(ENF_PlayerActionType PlayerActionType)
{
	OpenOption(PlayerActionType);
	IsCombatAction(PlayerActionType);
	IsBuildShopAction(PlayerActionType);
}

	#pragma region Actions
	void ANF_PlayerController::IsBuildShopAction(ENF_PlayerActionType PlayerActionType)
	{
		if (CurrentBuildShopType == ENF_BuildShopUIState::BuildOpened)
		{
			NF_BROADCAST_TO_PLAYER_DELEGATE_TwoParams(OnPlayerBindingSkill, this, PlayerActionType);
			return;
		}
	}

	void ANF_PlayerController::IsCombatAction(ENF_PlayerActionType PlayerActionType)
	{
		if (CurrentBuildShopType == ENF_BuildShopUIState::BuildOpened) return;
		if (IsFromScoreboardButton(PlayerActionType) == true) return;
		
	
		/*Toggle 옵션 키 (test용도)
		if (PlayerActionType == ENF_PlayerActionType::ToggleSettingButton)
		{
			bIsToggleZoom_PC = !bIsToggleZoom_PC;
			UKismetSystemLibrary::PrintString(this, FString::Printf(TEXT("토글 실행 %d"), bIsToggleZoom_PC));
			return;
		}*/
		
		if (PlayerActionType == ENF_PlayerActionType::ZoomIn || PlayerActionType == ENF_PlayerActionType::ZoomOut)
		{
			ZoomSelector(PlayerActionType);
			return;
		}
	
		NF_BROADCAST_TO_PLAYER_DELEGATE_TwoParams(OnPlayerAction, this, PlayerActionType);
	}

	void ANF_PlayerController::ZoomSelector(ENF_PlayerActionType PlayerActionType)
	{
		if (PlayerActionType == ENF_PlayerActionType::ZoomIn)
		{
			if (bIsToggleZoom_PC == false)
			{
				NF_BROADCAST_TO_PLAYER_DELEGATE_TwoParams(OnPlayerAction, this, PlayerActionType);
				return;
			}
			
			if (bIsToggleZoom_PC == true && bIsZoomIn == false)
			{
				bIsZoomIn = true;
				NF_BROADCAST_TO_PLAYER_DELEGATE_TwoParams(OnPlayerAction, this, PlayerActionType);
			}
			
			else if (bIsToggleZoom_PC == true && bIsZoomIn == true)
			{
				bIsZoomIn = false;
				PlayerActionType = ENF_PlayerActionType::ZoomOut;
				NF_BROADCAST_TO_PLAYER_DELEGATE_TwoParams(OnPlayerAction, this, PlayerActionType);
			}
		}
		if (bIsToggleZoom_PC == false && PlayerActionType == ENF_PlayerActionType::ZoomOut)
		{
			NF_BROADCAST_TO_PLAYER_DELEGATE_TwoParams(OnPlayerAction, this, PlayerActionType);
			return;
		}
		return;
	}

	void ANF_PlayerController::OpenOption(ENF_PlayerActionType PlayerActionType)
	{	
		if (PlayerActionType == ENF_PlayerActionType::OpenOption)
		{
			if (IsValid(NF_PlayerControllerDataAsset) == false) return;
			
			if (CurrentBuildShopType == ENF_BuildShopUIState::BuildOpened) return;
	
			if (IsLocalController() == false || GetLocalPlayer() == nullptr) return;

			if (NF_PlayerControllerDataAsset->OptionsWidgetClass == nullptr || NF_PlayerControllerDataAsset->OptionsWidgetClass->HasAnyClassFlags(CLASS_Abstract))
			{
				UE_LOG(LogTemp, Warning, TEXT("Assign WBP_Option to OptionsWidgetClass on the PlayerController defaults."));
				return;
			}

			auto* NF_UIManagerSubsystem = GetLocalPlayer()->GetSubsystem<UNF_UIManagerSubsystem>();
			if (IsValid(NF_UIManagerSubsystem) == false) return;
		
			NF_UIManagerSubsystem->PushModal(NF_PlayerControllerDataAsset->OptionsWidgetClass);
			
			return;
		}
	}

	void ANF_PlayerController::OnChangedToggleOption(APlayerController* PlayerController, const FNF_InputModeSettings& ToggleOption)
	{
		if (IsLocalController() == true && this == PlayerController)
		{
			bIsToggleZoom_PC = ToggleOption.bIsZoomToggle;
			bIsSprintToggle_PC = ToggleOption.bIsSprintToggle;
			bIsWalkToggle_PC = ToggleOption.bIsWalkToggle;
			bIsCrouchToggle_PC = ToggleOption.bIsCrouchToggle;
			
			UMotionMatchingComponent* MotionMatchingComponent = UMotionMatchingInputLibrary::GetControlledMotionMatchingComponent(this);
			if (IsValid(MotionMatchingComponent) == false) return;
			
			MotionMatchingComponent->SetSprintToggle(bIsSprintToggle_PC);
			MotionMatchingComponent->SetWalkToggle(bIsWalkToggle_PC);
			MotionMatchingComponent->SetCrouchToggle(bIsCrouchToggle_PC);
		}
	}
	#pragma endregion
#pragma endregion


#pragma region BuildShop
void ANF_PlayerController::OnInteractBuildShop(APlayerController* SendController, ENF_BuildShopUIState BuildShopType)
{
	if (SendController != this) return;
	
	CurrentBuildShopType = BuildShopType;
	
	if (BuildShopType == ENF_BuildShopUIState::BuildOpened)
	{
		ReleaseGameplayInputForUI();
		
		SetIgnoreMoveInput(true);
		SetIgnoreLookInput(true);
	}
	else if (BuildShopType == ENF_BuildShopUIState::BuildClosed)
	{
		ResetIgnoreMoveInput();
		ResetIgnoreLookInput();
	}
	
	if (IsLocalController() == true)
	{
		if (IsValid(GetPawn()) == false) return;
		
		auto* MotionMatchingComponent = GetPawn()->FindComponentByClass<UMotionMatchingComponent>();
		if (IsValid(MotionMatchingComponent) == false) return;
		
		if (BuildShopType == ENF_BuildShopUIState::BuildOpened)
		{
			MotionMatchingComponent->SetFeatureEnabled(EMotionMatchingFeature::Jump, false);
			MotionMatchingComponent->SetFeatureEnabled(EMotionMatchingFeature::Traversal, false);
		}
		
		if (BuildShopType == ENF_BuildShopUIState::BuildClosed)
		{
			MotionMatchingComponent->SetFeatureEnabled(EMotionMatchingFeature::Jump, true);
			MotionMatchingComponent->SetFeatureEnabled(EMotionMatchingFeature::Traversal, true);
		}
	}
}


void ANF_PlayerController::ReleaseGameplayInputForUI()
{
	bIsZoomIn = false;
	NF_BROADCAST_TO_PLAYER_DELEGATE_TwoParams(OnPlayerAction,this,ENF_PlayerActionType::ZoomOut);
	NF_BROADCAST_TO_PLAYER_DELEGATE_TwoParams(OnPlayerAction,this,ENF_PlayerActionType::StopFire);
}
#pragma endregion


#pragma region UI
void ANF_PlayerController::NotifyWeaponHitConfirmed()
{
	if (HasAuthority() == true)
	{
		ClientRPC_NotifyWeaponHitConfirmed();
	}
}

void ANF_PlayerController::NotifyDamageReceived()
{
	if (HasAuthority() == true)
	{
		ClientRPC_NotifyDamageReceived();
	}
}


void ANF_PlayerController::ClientRPC_NotifyWeaponHitConfirmed_Implementation()
{
	if (IsLocalController() == true)
	{
		NF_BROADCAST_TO_PLAYER_DELEGATE(OnWeaponHitConfirmed);
	}
}


void ANF_PlayerController::AuthorityNotifyTeamHit(APawn* TargetPawn)
{
	const int32 TeamID =GetPlayerState<ANF_PlayerState>()->GetNFTeamID();

	// 자신팀 피해 제외
	if (TeamID == TargetPawn->GetPlayerState<ANF_PlayerState>()->GetNFTeamID()) return;

	const double HitTime = GetWorld()->GetGameState()->GetServerWorldTimeSeconds();

	for (FConstPlayerControllerIterator It =GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		auto* Member =Cast<ANF_PlayerController>(It->Get());
		if (IsValid(Member) == false) continue;

		if (Member->GetPlayerState<ANF_PlayerState>()->GetNFTeamID() == TeamID)
		{
			Member->ClientRPC_NotifyTeamHit(TargetPawn, HitTime); //클라RPC 호출
		}
	}
}

void ANF_PlayerController::ClientRPC_ShowNotification_Implementation(ENF_NotificationType Type)
{
	UWorld* World = GetWorld();
	if (!IsValid(World)) return;

	if (ANF_GameState* NFGameState = World->GetGameState<ANF_GameState>())
	{
		NFGameState->LocalShowNotification(Type);
	}
}

void ANF_PlayerController::ClientRPC_NotifyTeamHit_Implementation(APawn* TargetPawn,double HitServerTime)
{
	NF_EnemyStatusDisplayComponent->NotifyTeamHit(TargetPawn,HitServerTime);
}

void ANF_PlayerController::ClientRPC_NotifyDamageReceived_Implementation()
{
	if (IsLocalController() == true)
	{
		NF_BROADCAST_TO_PLAYER_DELEGATE_OneParam(OnDamageReceived,this);
	}
}


void ANF_PlayerController::CreateGameHUD()
{
	if (!IsLocalController() || !IsValid(NF_PlayerControllerDataAsset)) return;

	UNF_UIManagerSubsystem* UIManager = ULocalPlayer::GetSubsystem<UNF_UIManagerSubsystem>(GetLocalPlayer());

	if (!IsValid(UIManager)) return;

	UIManager->StartMatchHUD(NF_PlayerControllerDataAsset->GameHUDClass, NF_PlayerControllerDataAsset->SpectatorHUDClass);
}


void ANF_PlayerController::RefreshViewModel()
{
	auto* ViewModelSubsystem = ULocalPlayer::GetSubsystem<UNF_ViewModelSubsystem>(GetLocalPlayer());
	if (IsValid(ViewModelSubsystem) == false) return;

	ViewModelSubsystem->RefreshViewModelContext();
}

bool ANF_PlayerController::IsFromScoreboardButton(ENF_PlayerActionType PlayerActionType)
{
	if (IsLocalController() == true)
	{
		if (PlayerActionType == ENF_PlayerActionType::ScoreboardOn)
		{
			if (IsValid(ScoreboardWidget) == false)
			{
				if (NF_PlayerControllerDataAsset->ScoreboardWidget == nullptr) return true;

				ScoreboardWidget = CreateWidget<UNF_ScoreboardWidget>(this, NF_PlayerControllerDataAsset->ScoreboardWidget);
				ScoreboardWidget->AddToViewport();
			}

			ScoreboardWidget->ShowBoard();
			return true;
		}
	
		if (PlayerActionType == ENF_PlayerActionType::ScoreBoardOff)
		{
			if (IsValid(ScoreboardWidget) == true)
			{
				ScoreboardWidget->HideBoard();
			}
			return true;
		}
	}
	return false;
}
#pragma endregion 



#pragma region NotDevelopedByMe
void ANF_PlayerController::RefreshMiniMap()
{
	GetMinimapRevealRegistry();
	GetWorldTimerManager().SetTimer(MinimapRevealTimer, this, &ThisClass::UpdateMinimapReveals, 0.2f, true);
}


UNF_MinimapRevealRegistry* ANF_PlayerController::GetMinimapRevealRegistry()
{
	if (!MinimapRevealRegistry)
	{
		MinimapRevealRegistry = NewObject<UNF_MinimapRevealRegistry>(this);
		MinimapRevealRegistry->Initialize(this);
	}
	return MinimapRevealRegistry;
}


void ANF_PlayerController::UpdateMinimapReveals()
{
	if (HasAuthority())
	{
		TArray<FNF_MinimapRevealMarker> Markers;
		GetMinimapRevealRegistry()->BuildServerSnapshot(Markers);
		if (!Markers.IsEmpty() || bSentMinimapReveals)
		{
			ClientReceiveMinimapReveals(Markers);
		}
		bSentMinimapReveals = !Markers.IsEmpty();
	}
	if (IsLocalController()) { GetMinimapRevealRegistry()->ExpireClientSnapshot(); }
}


void ANF_PlayerController::ClientReceiveMinimapReveals_Implementation(const TArray<FNF_MinimapRevealMarker>& Markers)
{
	GetMinimapRevealRegistry()->ReceiveSnapshot(Markers, 1.0f);
}


void ANF_PlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(MinimapRevealTimer);
	if (MinimapRevealRegistry) { MinimapRevealRegistry->Clear(); }
	ClearMatchingTimer();
	Super::EndPlay(EndPlayReason);
}


void ANF_PlayerController::ClientHandleMatchCompleted_Implementation(const FNF_MatchResult& Result)
{
	if (IsValid(NF_MatchResultPresenterComponent) == false)
	{
		UE_LOG(LogTemp,Error,TEXT("[NF MatchResult] 결과 Presenter가 없어 자동 복귀를 처리할 수 없습니다."));

		return;
	}

	NF_MatchResultPresenterComponent->RequestReturnToMatchmaking(Result);
}
#pragma endregion


#pragma region Spectator
void ANF_PlayerController::BindTeamSpectatorFunction()
{
	if (IsValid(TeamSpectatorComponent) == true)
	{
		auto* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent);
		TeamSpectatorComponent->BindSpectatorInput(EnhancedInputComponent);
	}
	
}
#pragma endregion 


#pragma region MatchSystem
void ANF_PlayerController::SubmitPendingMatchTeams()
{

	const ANF_GameState* State = GetWorld() ? GetWorld()->GetGameState<ANF_GameState>() : nullptr;

	if (State && State->GetMatchPhase() != ENF_MatchPhase::Waiting)
	{

		// 팀 배정이 끝나 매치가 시작됐으면 더 보낼 필요가 없다.

		GetWorldTimerManager().ClearTimer(MatchTeamSubmissionTimer);

		return;

	}

	if (!IsLocalController() || GetNetMode() != NM_Client || !PlayerState) return;

	UNF_MatchmakingSubsystem* Match = GetGameInstance() ? GetGameInstance()->GetSubsystem<UNF_MatchmakingSubsystem>() : nullptr;

	TArray<FNFMatchTeamAssignment> Teams;

	if (!Match || !Match->HasDedicatedServerAllocation() || !Match->GetPendingMatchTeams(Teams)) return;

	const FString PlayerId = Match->GetLocalMatchPlayerId();

	if (!PlayerId.IsEmpty())
	{

		ServerSubmitMatchTeams(PlayerId, Teams);

	}

}


void ANF_PlayerController::ServerSubmitMatchTeams_Implementation(const FString& ClaimedPlayerId, const TArray<FNFMatchTeamAssignment>& Teams)
{
	// 제출자 검증·서명 비교·중복 적용 방지는 UNF_DedicatedMatchSubsystem::SubmitTeamAssignments가 처리한다.
	if (UNF_DedicatedMatchSubsystem* Match = GetGameInstance() ? GetGameInstance()->GetSubsystem<UNF_DedicatedMatchSubsystem>() : nullptr)
	{
		Match->SubmitTeamAssignments(this, ClaimedPlayerId, Teams);
	}
}


void ANF_PlayerController::MatchingTimer()
{
	if (IsLocalController() && GetNetMode() == NM_Client)
	{
		GetWorldTimerManager().SetTimer(MatchTeamSubmissionTimer, this,&ThisClass::SubmitPendingMatchTeams, 1.0f, true);
		SubmitPendingMatchTeams();
	}
}


void ANF_PlayerController::ClearMatchingTimer()
{
	GetWorldTimerManager().ClearTimer(MatchTeamSubmissionTimer);
}
#pragma endregion 
