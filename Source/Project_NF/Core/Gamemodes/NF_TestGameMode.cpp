#include "NF_TestGameMode.h"

#include "AbilitySystemComponent.h"
#include "Core/Component/Boss/NF_BossEncounterComponent.h"
#include "Core/Component/Build/NF_BuildReadyComponent.h"
#include "Core/Component/Escape/NF_EscapeKeyComponent.h"
#include "Core/Component/NF_PlayerRespawnComponent.h"
#include "Common/Data/Struct/NF_BossDefeatResult.h"
#include "Engine/World.h"
#include "Enemy/Boss/Character/NF_BossBase.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Core/Match/NF_DedicatedMatchSubsystem.h"
#include "NF_GameState.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Player/State/NF_PlayerState.h"
#include "TimerManager.h"

ANF_TestGameMode::ANF_TestGameMode()
{
	InitialRequiredPlayers = 4;
}

bool ANF_TestGameMode::ShouldUseDedicatedMatchSubsystem() const
{
	return false;
}

bool ANF_TestGameMode::RequestEscapeTest(ANF_PlayerState* Requester, FString& OutMessage)
{
	OutMessage.Empty();
#if UE_BUILD_SHIPPING || UE_BUILD_TEST
	OutMessage = TEXT("이 빌드에서는 테스트 치트를 사용할 수 없습니다.");
	return false;
#else
	if (!HasAuthority() || GetWorld()->WorldType != EWorldType::PIE || ShouldUseDedicatedMatchSubsystem())
	{
		OutMessage = TEXT("PIE 테스트 게임모드의 서버에서만 실행할 수 있습니다.");
		return false;
	}

	ANF_GameState* NFGameState = GetGameState<ANF_GameState>();
	if (!IsValid(NFGameState) || IsMatchEnding())
	{
		OutMessage = TEXT("종료되었거나 준비되지 않은 매치에서는 실행할 수 없습니다.");
		return false;
	}

	if (!AreTeamsReady())
	{
		OutMessage = TEXT("팀 배정, 최초 스폰 및 GAS 연결이 완료된 뒤 실행하세요.");
		return false;
	}

	const ENF_MatchPhase Phase = NFGameState->GetMatchPhase();
	if (Phase != ENF_MatchPhase::Build && Phase != ENF_MatchPhase::Farming)
	{
		OutMessage = TEXT("NF_TestEscape는 Build 또는 Farming에서 한 번 실행할 수 있습니다. 현재 상태는 NF_PrintMatchState로 확인하세요.");
		return false;
	}

	if (!ValidateEscapeTestRequester(*NFGameState, Requester, OutMessage))
	{
		return false;
	}

	UNF_EscapeKeyComponent* KeyComponent = GetEscapeKeyComponent();
	if (!IsValid(KeyComponent))
	{
		OutMessage = TEXT("탈출 테스트에 필요한 Core 컴포넌트가 없습니다.");
		return false;
	}
	if (KeyComponent->GetInitState() != ENF_KeyInitState::NotStarted)
	{
		OutMessage = TEXT("이미 열쇠 초기 지급이 시작되었습니다. 새 PIE 세션에서 실행하세요.");
		return false;
	}
	if (!KeyComponent->ValidateInitialAssignmentSettings(OutMessage))return false;
	UNF_BossEncounterComponent* BossEncounter = GetBossEncounterComponent();
	if (IsValid(BossEncounter) && IsValid(BossEncounter->GetActiveBoss()))
	{
		OutMessage = TEXT("보스가 활성화된 상태입니다. 보스 출현 전에 실행하세요.");
		return false;
	}

	if (!TryEnterEscapeForTest())
	{
		OutMessage = TEXT("Escape 전환에 실패했습니다.");
		return false;
	}

	// 보스 처치 이벤트와 보상은 만들지 않고, 기존 최초 열쇠 지급 절차만 재사용한다.
	FNF_BossDefeatResult TestResult;
	TestResult.LastHitPlayerState = Requester;
	TestResult.LastHitPlayerID = Requester->GetPlayerId();
	KeyComponent->BeginInitialAssignment(TestResult);
	if (IsMatchEnding() || KeyComponent->GetInitState() == ENF_KeyInitState::Failed)
	{
		OutMessage = TEXT("열쇠 지급에 실패했습니다. Output Log의 EscapeKey 로그를 확인하세요.");
		return false;
	}
	if (!KeyComponent->IsKeyHolder(Requester))
	{
		OutMessage = TEXT("Escape로 전환했습니다. 열쇠 지급은 재시도 중입니다. NF_PrintMatchState로 확인하세요.");
		return true;
	}

	OutMessage = FString::Printf(TEXT("Escape 테스트 준비 완료. 열쇠 보유자 PlayerId=%d, TeamId=%d. 팀원과 탈출구로 이동하세요."),
		Requester->GetPlayerId(), Requester->NF_TeamID);
	return true;
#endif
}

bool ANF_TestGameMode::ValidateEscapeTestRequester(
	const ANF_GameState& NFGameState, ANF_PlayerState* Requester, FString& OutMessage) const
{
	if (!IsValid(Requester) || Requester->GetWorld() != GetWorld() ||
		!NFGameState.PlayerArray.Contains(Requester) || Requester->NF_TeamID < 1 || Requester->NF_TeamID > 4)
	{
		OutMessage = TEXT("명령을 실행한 플레이어의 팀 배정 정보를 확인할 수 없습니다.");
		return false;
	}

	int32 TeamMemberCount = 0;
	for (APlayerState* BaseState : NFGameState.PlayerArray)
	{
		const ANF_PlayerState* Member = Cast<ANF_PlayerState>(BaseState);
		if (IsValid(Member) && Member->NF_TeamID == Requester->NF_TeamID)++TeamMemberCount;
	}
	if (TeamMemberCount != 2)
	{
		OutMessage = TEXT("실제 탈출 판정에는 같은 팀 2명이 필요합니다. PIE 인원과 InitialRequiredPlayers를 2명 이상으로 맞추세요.");
		return false;
	}

	APawn* Pawn = Requester->GetPawn();
	UAbilitySystemComponent* ASC = Requester->GetAbilitySystemComponent();
	if (!IsValid(Pawn) || !IsValid(ASC) || ASC->GetAvatarActor() != Pawn ||
		ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead) ||
		ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed))
	{
		OutMessage = TEXT("명령을 실행한 플레이어가 생존 상태이고 GAS Avatar 연결이 완료되어야 합니다.");
		return false;
	}

	return true;
}

bool ANF_TestGameMode::TryEnterEscapeForTest()
{
	const ANF_GameState* NFGameState = GetGameState<ANF_GameState>();
	UNF_BuildReadyComponent* BuildReady = GetBuildReadyComponent();
	UNF_PlayerRespawnComponent* Respawn = FindComponentByClass<UNF_PlayerRespawnComponent>();
	if (!HasAuthority() || IsMatchEnding() || !IsValid(NFGameState) || !IsValid(BuildReady) || !IsValid(Respawn))
	{
		return false;
	}

	StopPhaseTimer();
	BuildReady->CancelResolve();
	Respawn->LockRespawnsAfterBossDefeat();
	EnterEscape();
	return !IsMatchEnding() && NFGameState->GetMatchPhase() == ENF_MatchPhase::Escape;
}

FString ANF_TestGameMode::BuildMatchDebugState() const
{
#if UE_BUILD_SHIPPING || UE_BUILD_TEST
	return TEXT("이 빌드에서는 테스트 치트를 사용할 수 없습니다.");
#else
	if (!HasAuthority() || GetWorld()->WorldType != EWorldType::PIE)
	{
		return TEXT("PIE 테스트 게임모드의 서버에서만 상태를 조회할 수 있습니다.");
	}

	const ANF_GameState* NFGameState = GetGameState<ANF_GameState>();
	if (!IsValid(NFGameState))return TEXT("NF_GameState가 없습니다.");

	const FNF_KeyPublicState KeyState = NFGameState->GetKeyPublicState();
	int32 HolderId = INDEX_NONE;
	if (IsValid(KeyState.Holder))HolderId = KeyState.Holder->GetPlayerId();
	FString Result = FString::Printf(TEXT("Phase=%s, TeamsReady=%d, Players=%d/%d, Remaining=%.1f\nKeyState=%s, HolderPlayerId=%d"),
		*UEnum::GetValueAsString(NFGameState->GetMatchPhase()), AreTeamsReady(),
		NumPlayers, InitialRequiredPlayers, NFGameState->GetRemainingPhaseTime(),
		*UEnum::GetValueAsString(KeyState.State), HolderId);

	if (const UNF_EscapeKeyComponent* KeyComponent = FindComponentByClass<UNF_EscapeKeyComponent>())
	{
		Result += FString::Printf(TEXT(", KeyInit=%s"), *UEnum::GetValueAsString(KeyComponent->GetInitState()));
	}
	for (APlayerState* BaseState : NFGameState->PlayerArray)
	{
		const ANF_PlayerState* State = Cast<ANF_PlayerState>(BaseState);
		if (!IsValid(State))continue;
		const APawn* Pawn = State->GetPawn();
		const UAbilitySystemComponent* ASC = State->GetAbilitySystemComponent();
		const bool bGASReady = IsValid(Pawn) && IsValid(ASC) && ASC->GetAvatarActor() == Pawn;
		Result += FString::Printf(TEXT("\nPlayerId=%d, TeamId=%d, Pawn=%s, GASReady=%d"),
			State->GetPlayerId(), State->NF_TeamID, *GetNameSafe(Pawn), bGASReady);
	}
	return Result;
#endif
}

void ANF_TestGameMode::BeginPlay()
{
	// 부모의 Waiting 초기화 중 정리가 발생해도 재시도 타이머를 시작하지 않는다.
	OnMatchCleanup.AddUObject(this, &ThisClass::StopTeamAssignment);

	Super::BeginPlay();

	if (!HasAuthority() || bTeamAssignmentStopped)
	{
		return;
	}

	// 현재 프로젝트는 팀 ID 1~4를 사용한다. 테스트에서도 팀당 최대 2명이다.
	if (InitialRequiredPlayers < 1 || InitialRequiredPlayers > 8)
	{
		UE_LOG(LogTemp, Error, TEXT("[TestGameMode] 테스트 인원은 1~8이어야 합니다. Current=%d"), InitialRequiredPlayers);
		StopTeamAssignment();
		NFAbortMatch(TEXT("테스트 게임모드의 인원 설정이 잘못되었습니다."));
		return;
	}

	GetWorldTimerManager().SetTimer(
		TeamAssignmentTimerHandle,
		this,
		&ThisClass::TryAssignTeams,
		0.2f,
		true);

	TryAssignTeams();
}

void ANF_TestGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	if (!HasAuthority() || bTeamAssignmentStopped || AreTeamsReady() || !IsValid(NewPlayer))
	{
		return;
	}

	ANF_PlayerState* PlayerState = NewPlayer->GetPlayerState<ANF_PlayerState>();
	if (IsValid(PlayerState))
	{
		LoginOrder.AddUnique(TWeakObjectPtr<ANF_PlayerState>(PlayerState));
	}

	// 접속 인원과 PlayerState가 모이면 Pawn 생성 전에 팀을 배정한다.
}

void ANF_TestGameMode::Logout(AController* Exiting)
{
	if (IsValid(Exiting))
	{
		LoginOrder.Remove(TWeakObjectPtr<ANF_PlayerState>(
			Exiting->GetPlayerState<ANF_PlayerState>()));
	}

	Super::Logout(Exiting);
}

void ANF_TestGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopTeamAssignment();
	OnMatchCleanup.RemoveAll(this);
	LoginOrder.Reset();

	Super::EndPlay(EndPlayReason);
}

void ANF_TestGameMode::StopTeamAssignment()
{
	bTeamAssignmentStopped = true;
	GetWorldTimerManager().ClearTimer(TeamAssignmentTimerHandle);
}

void ANF_TestGameMode::TryAssignTeams()
{
	if (!HasAuthority() || bTeamAssignmentStopped || AreTeamsReady())
	{
		StopTeamAssignment();
		return;
	}

	const ANF_GameState* NFGameState = GetGameState<ANF_GameState>();
	if (!IsValid(NFGameState))
	{
		return;
	}

	if (NFGameState->GetMatchPhase() != ENF_MatchPhase::Waiting)
	{
		StopTeamAssignment();
		return;
	}

	// 마감 이후에는 배정하지 않는다. 타임아웃 처리는 부모의 Waiting 타이머가 담당한다.
	if (NFGameState->GetRemainingPhaseTime() <= 0.0)
	{
		return;
	}

	LoginOrder.RemoveAll([](const TWeakObjectPtr<ANF_PlayerState>& Entry)
	{
		return !Entry.IsValid();
	});

	if (GetNumPlayers() != InitialRequiredPlayers || LoginOrder.Num() != InitialRequiredPlayers)
	{
		return;
	}

	// Pawn과 GAS Avatar는 팀 배정 이후 부모 GameMode에서 생성 및 확인한다.
	for (const TWeakObjectPtr<ANF_PlayerState>& Entry : LoginOrder)
	{
		ANF_PlayerState* PlayerState = Entry.Get();
		if (!IsValid(PlayerState) || !IsValid(PlayerState->GetPlayerController()))
		{
			return;
		}
	}

	constexpr int32 TestPlayersPerTeam = 2;
	TArray<FNFServerTeamIdAssignment> Assignments;
	Assignments.Reserve(LoginOrder.Num());

	for (int32 Index = 0; Index < LoginOrder.Num(); ++Index)
	{
		ANF_PlayerState* PlayerState = LoginOrder[Index].Get();
		const int32 TeamId = (Index / TestPlayersPerTeam) + 1;

		if (!IsValid(PlayerState))
		{
			return;
		}

		if (PlayerState->NF_TeamID != TeamId)
		{
			if (!PlayerState->SetNFTeamID(TeamId))
			{
				StopTeamAssignment();
				NFAbortMatch(TEXT("테스트 팀 ID 적용에 실패했습니다."));
				return;
			}
		}

		FNFServerTeamIdAssignment& Assignment = Assignments.AddDefaulted_GetRef();
		Assignment.PlayerState = PlayerState;
		Assignment.TeamId = TeamId;
	}

	// 팀 배정은 한 번만 제출한다. 이후 스폰 및 GAS 준비 재확인은 부모가 담당한다.
	HandleServerTeamIdsAssigned(Assignments);
	UE_LOG(LogTemp, Log, TEXT("[TestGameMode] 접속 순서 기준 팀 배정 제출. Players=%d, PlayersPerTeam=%d"), Assignments.Num(), TestPlayersPerTeam);
	StopTeamAssignment();
}
