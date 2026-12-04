#include "Core/Component/NF_EscapeComponent.h"

#include "AbilitySystemComponent.h"
#include "Core/NF_GameMode.h"
#include "Core/NF_GameState.h"
#include "Core/Component/NF_EscapeKeyComponent.h"
#include "Core/Spawn/NF_EscapeSpawnPoint.h"
#include "Data/DataAsset/NF_GameModeDataAsset.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "GamePlay/EscapeZone/NF_EscapeZone.h"
#include "Player/Controller/NF_PlayerController.h"
#include "Player/State/NF_PlayerState.h"
#include "TimerManager.h"

UNF_EscapeComponent::UNF_EscapeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);
}

bool UNF_EscapeComponent::HasServerAuthority() const
{
	return IsValid(GetOwner()) && GetOwner()->HasAuthority();
}

double UNF_EscapeComponent::GetServerTime() const
{
	const UWorld* World = GetWorld();
	if (!IsValid(World)) return 0.0;

	const ANF_GameState* GameState = World->GetGameState<ANF_GameState>();
	if (!IsValid(GameState)) return 0.0;

	return GameState->GetServerWorldTimeSeconds();
}

bool UNF_EscapeComponent::TrySpawnEscapeZone(const UNF_GameModeDataAsset* Settings, FString& OutError)
{
	OutError.Reset();
	if (!IsValid(Settings) || !Settings->EscapeZoneClass)
	{
		OutError = TEXT("탈출문 생성 DA 또는 탈출문 클래스가 지정되지 않았습니다.");
		return false;
	}

	TArray<AActor*> SpawnPoints;
	UGameplayStatics::GetAllActorsOfClass(this, ANF_EscapeSpawnPoint::StaticClass(), SpawnPoints);

	const int32 RequiredCount = Settings->RequiredSpawnPointCount;
	if (RequiredCount < 1 || SpawnPoints.Num() != RequiredCount)
	{
		OutError = FString::Printf(
			TEXT("탈출문 후보 수가 설정과 일치하지 않습니다. 설정=%d, 맵=%d"), RequiredCount, SpawnPoints.Num());
		return false;
	}

	const int32 SelectedIndex = FMath::RandRange(0, SpawnPoints.Num() - 1);
	const AActor* SelectedPoint = SpawnPoints[SelectedIndex];

	const FTransform ZoneTransform(SelectedPoint->GetActorRotation(), SelectedPoint->GetActorLocation());
	SpawnedEscapeZone = GetWorld()->SpawnActorDeferred<ANF_EscapeZone>(
		Settings->EscapeZoneClass, ZoneTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

	if (!IsValid(SpawnedEscapeZone))
	{
		OutError = FString::Printf(TEXT("탈출문 생성 실패. Point=%s"), *GetNameSafe(SelectedPoint));
		return false;
	}

	SpawnedEscapeZone->AuthoritySetZoneRadius(Settings->EscapeZoneRadius);
	SpawnedEscapeZone->FinishSpawning(ZoneTransform);
	return true;
}

void UNF_EscapeComponent::DestroyEscapeZone()
{
	if (IsValid(SpawnedEscapeZone))
	{
		SpawnedEscapeZone->Destroy();
	}
	SpawnedEscapeZone = nullptr;
}

bool UNF_EscapeComponent::CanHolderContinueEscape(ANF_PlayerState& Holder, ANF_EscapeZone& Zone) const
{
	// 열쇠 보유자는 탈출 진행 내내 생존, 행동 가능, 범위 안 상태여야 한다.
	UAbilitySystemComponent* HolderASC = Holder.GetAbilitySystemComponent();
	if (!IsValid(HolderASC))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: MissingHolderASC"));
		return false;
	}
	if (HolderASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: HolderDead"));
		return false;
	}
	if (HolderASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: HolderDowned"));
		return false;
	}

	APawn* HolderPawn = Holder.GetPawn();
	if (!IsValid(HolderPawn) || HolderASC->GetAvatarActor() != HolderPawn || !Zone.ContainsPawn(HolderPawn))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: HolderPawnAvatarOrRange Pawn=%s Avatar=%s InRange=%d"),
			*GetNameSafe(HolderPawn), *GetNameSafe(HolderASC->GetAvatarActor()), Zone.ContainsPawn(HolderPawn));
		return false;
	}

	return true;
}

FNF_EscapeValidationResult UNF_EscapeComponent::EvaluateTeammateEscapeState(ANF_PlayerState& Holder, ANF_PlayerState& Teammate, ANF_EscapeZone& Zone) const
{
	FNF_EscapeValidationResult Result;
	Result.Holder = &Holder;
	Result.Teammate = &Teammate;

	UAbilitySystemComponent* CurrentTeammateASC = Teammate.GetAbilitySystemComponent();
	if (!IsValid(CurrentTeammateASC))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: MissingTeammateASC"));
		return FNF_EscapeValidationResult();
	}

	// 팀원이 사망했다면 Pawn과 범위 상태에 관계없이 20초 단독 탈출 규칙을 적용한다.
	if (CurrentTeammateASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead))
	{
		Result.State = ENF_EscapeValidationState::SoloReady;
		return Result;
	}

	// 다운은 사망으로 보지 않으며, 회복하거나 사망할 때까지 진행을 멈춘다.
	if (CurrentTeammateASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed))
	{
		Result.State = ENF_EscapeValidationState::WaitingForTeammate;
		return Result;
	}

	APawn* TeammatePawn = Teammate.GetPawn();
	if (!IsValid(TeammatePawn) || CurrentTeammateASC->GetAvatarActor() != TeammatePawn)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: TeammatePawnOrAvatar Pawn=%s Avatar=%s"),
			*GetNameSafe(TeammatePawn), *GetNameSafe(CurrentTeammateASC->GetAvatarActor()));
		return FNF_EscapeValidationResult();
	}

	if (!Zone.ContainsPawn(TeammatePawn))
	{
		Result.State = ENF_EscapeValidationState::WaitingForTeammate;
		return Result;
	}

	Result.State = ENF_EscapeValidationState::TeamReady;
	return Result;
}

FNF_EscapeValidationResult UNF_EscapeComponent::EvaluateEscapeRequest(ANF_EscapeZone* Zone, ANF_PlayerState* Requester) const
{
	FNF_EscapeValidationResult Result;

	const ANF_GameMode* GameMode = Cast<ANF_GameMode>(GetOwner());
	if (!HasServerAuthority() || !IsValid(GameMode) || GameMode->IsMatchEnding())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: AuthorityOrMatchEnding"));
		return Result;
	}
	if (!IsValid(Zone) || Zone != SpawnedEscapeZone.Get())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Escape] 이번 매치의 탈출문과 일치하지 않습니다. 요청=%s 활성=%s"),
			*GetNameSafe(Zone),
			*GetNameSafe(SpawnedEscapeZone.Get()));
		return Result;
	}
	if (Zone->GetWorld() != GetWorld() || !IsValid(Requester) || Requester->GetWorld() != GetWorld())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: InvalidZoneOrRequesterWorld"));
		return Result;
	}

	const ANF_GameState* NFGameState = GetWorld()->GetGameState<ANF_GameState>();
	if (!IsValid(NFGameState))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: MissingGameState"));
		return Result;
	}
	if (NFGameState->GetMatchPhase() != ENF_MatchPhase::Escape)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: NotEscapePhase Phase=%d"), static_cast<int32>(NFGameState->GetMatchPhase()));
		return Result;
	}
	const UNF_EscapeKeyComponent* EscapeKeyComponent = GameMode->GetEscapeKeyComponent();
	if (!IsValid(EscapeKeyComponent))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: MissingKeyComponent"));
		return Result;
	}

	ANF_PlayerState* Holder = EscapeKeyComponent->GetKeyHolder();
	if (!IsValid(Holder) || Holder->GetWorld() != GetWorld() || !NFGameState->PlayerArray.Contains(Holder))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: InvalidKeyHolder Holder=%s"), *GetNameSafe(Holder));
		return Result;
	}

	// 탈출 상호작용은 같은 팀원이 대신할 수 없으며 열쇠 보유자가 직접 요청해야 한다.
	if (Requester != Holder || Holder->NF_TeamID <= 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: RequesterNotHolderOrInvalidTeam Requester=%s Holder=%s TeamId=%d"),
			*GetNameSafe(Requester), *GetNameSafe(Holder), Holder->NF_TeamID);
		return Result;
	}

	TArray<ANF_PlayerState*> TeamMembers;
	for (APlayerState* BasePlayerState : NFGameState->PlayerArray)
	{
		ANF_PlayerState* Member = Cast<ANF_PlayerState>(BasePlayerState);
		if (!IsValid(Member) || Member->NF_TeamID != Holder->NF_TeamID) continue;

		TeamMembers.Add(Member);
	}

	const int32 PlayersPerTeam = GameMode->GetMatchDefinition().PlayersPerTeam;
	if (TeamMembers.Num() != PlayersPerTeam)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: TeamMemberCount Expected=%d Count=%d TeamId=%d"),
			PlayersPerTeam, TeamMembers.Num(), Holder->NF_TeamID);
		return Result;
	}

	if (!CanHolderContinueEscape(*Holder, *Zone))
	{
		return Result;
	}

	if (PlayersPerTeam == 1)
	{
		Result.Holder = Holder;
		Result.State = ENF_EscapeValidationState::SoloReady;
		return Result;
	}

	ANF_PlayerState* Teammate = nullptr;
	for (ANF_PlayerState* Member : TeamMembers)
	{
		if (Member != Holder)
		{
			Teammate = Member;
			break;
		}
	}

	if (!IsValid(Teammate))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] ValidationRejected: MissingTeammate"));
		return Result;
	}

	return EvaluateTeammateEscapeState(*Holder, *Teammate, *Zone);
}

bool UNF_EscapeComponent::NotifyRequesterWithoutKey(ANF_PlayerState* Requester)
{
	if (!HasServerAuthority() || !IsValid(Requester)) return false;

	const ANF_GameMode* GameMode = Cast<ANF_GameMode>(GetOwner());
	ANF_GameState* NFGameState = GetWorld()->GetGameState<ANF_GameState>();
	if (!IsValid(GameMode) || !IsValid(NFGameState)) return false;
	if (NFGameState->GetMatchPhase() != ENF_MatchPhase::Escape) return false;

	const UNF_EscapeKeyComponent* EscapeKeyComponent = GameMode->GetEscapeKeyComponent();
	if (!IsValid(EscapeKeyComponent)) return false;
	if (EscapeKeyComponent->GetKeyHolder() == Requester) return false;

	const double Now = GetWorld()->GetTimeSeconds();
	const TWeakObjectPtr<ANF_PlayerState> RequesterKey(Requester);
	if (const double* LastTime = LastKeyRequiredNoticeTimes.Find(RequesterKey))
	{
		// 이전 안내가 아직 표시 중이면 다시 보내지 않는다.
		if (Now - *LastTime < KeyRequiredNoticeCooldownSeconds) return true;
	}

	ANF_PlayerController* PlayerController = Cast<ANF_PlayerController>(Requester->GetPlayerController());
	if (!IsValid(PlayerController)) return true;

	LastKeyRequiredNoticeTimes.Add(RequesterKey, Now);
	PlayerController->ClientRPC_ShowNotification(ENF_NotificationType::EscapeKeyRequired);
	return true;
}

bool UNF_EscapeComponent::TryStartEscape(ANF_EscapeZone* Zone, ANF_PlayerState* Requester)
{
	if (!HasServerAuthority() || bEscaping || !IsValid(Zone) || !IsValid(Requester))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] StartRejected Authority=%d AlreadyEscaping=%d Zone=%s Requester=%s"),
			HasServerAuthority(), bEscaping, *GetNameSafe(Zone), *GetNameSafe(Requester));
		return false;
	}
	if (NotifyRequesterWithoutKey(Requester))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] StartRejected: RequesterHasNoKey Requester=%s"), *GetNameSafe(Requester));
		return false;
	}
	const FNF_EscapeValidationResult Validation = EvaluateEscapeRequest(Zone, Requester);
	UE_LOG(LogTemp, Warning, TEXT("[Escape] Validation State=%d Holder=%s Teammate=%s"),
		static_cast<int32>(Validation.State), *GetNameSafe(Validation.Holder), *GetNameSafe(Validation.Teammate));
	if (IsValid(Validation.Teammate))
	{
		APawn* TeammatePawn = Validation.Teammate->GetPawn();
		UAbilitySystemComponent* ASC = Validation.Teammate->GetAbilitySystemComponent();
		if (IsValid(ASC))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Escape] Teammate Pawn=%s InRange=%d Dead=%d Downed=%d"),
				*GetNameSafe(TeammatePawn), Zone->ContainsPawn(TeammatePawn),
				ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead),
				ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed));
		}
	}
	if (!IsValid(Validation.Holder)) return false;
	if (Validation.State == ENF_EscapeValidationState::TeamReady && !IsValid(Validation.Teammate)) return false;

	// 팀원 대기 상태에서는 최초 카운트다운을 시작할 수 없다.
	if (Validation.State != ENF_EscapeValidationState::TeamReady &&
		Validation.State != ENF_EscapeValidationState::SoloReady)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] StartRejected: WaitingForTeammateOrInvalidState"));
		return false;
	}

	ActiveZone = Zone;
	ActiveRequester = Requester;
	StartingHolder = Validation.Holder;
	ActiveTeammate = Validation.Teammate;
	EscapingTeamId = Validation.Holder->NF_TeamID;
	bEscaping = true;

	BindTeammateDeathEvent();

	GetWorld()->GetTimerManager().SetTimer(
		MonitorTimerHandle,
		this,
		&ThisClass::MonitorEscape,
		0.1f,
		true);

	if (Validation.State == ENF_EscapeValidationState::SoloReady)
	{
		StartCountdown(ENF_EscapeState::CountingSolo, Zone->GetSoloEscapeDuration());
	}
	else
	{
		StartCountdown(ENF_EscapeState::CountingWithTeammate, Zone->GetTeamEscapeDuration());
	}

	UE_LOG(LogTemp, Warning, TEXT("[Escape] Started TeamId=%d Duration=%.1f"), EscapingTeamId, TotalDuration);
	return true;
}

void UNF_EscapeComponent::StartCountdown(const ENF_EscapeState NewState, float Duration)
{
	if (!bEscaping || !ActiveZone.IsValid()) return;

	Duration = FMath::Max(0.1f, Duration);
	EscapeState = NewState;
	TotalDuration = Duration;
	RemainingTime = Duration;
	EndServerTime = GetServerTime() + Duration;

	GetWorld()->GetTimerManager().ClearTimer(CompletionTimerHandle);
	GetWorld()->GetTimerManager().SetTimer(
		CompletionTimerHandle,
		this,
		&ThisClass::CompleteEscape,
		Duration,
		false);

	PublishProgress();
}

void UNF_EscapeComponent::PauseForTeammate()
{
	if (!bEscaping || EscapeState != ENF_EscapeState::CountingWithTeammate) return;

	RemainingTime = static_cast<float>(EndServerTime - GetServerTime());
	RemainingTime = FMath::Max(0.0f, RemainingTime);

	GetWorld()->GetTimerManager().ClearTimer(CompletionTimerHandle);
	EscapeState = ENF_EscapeState::PausedForTeammate;
	EndServerTime = 0.0;

	PublishProgress();
}

void UNF_EscapeComponent::ResumeWithTeammate()
{
	if (!bEscaping || EscapeState != ENF_EscapeState::PausedForTeammate) return;

	EscapeState = ENF_EscapeState::CountingWithTeammate;
	EndServerTime = GetServerTime() + RemainingTime;

	GetWorld()->GetTimerManager().SetTimer(
		CompletionTimerHandle,
		this,
		&ThisClass::CompleteEscape,
		FMath::Max(0.001f, RemainingTime),
		false);

	PublishProgress();
}

void UNF_EscapeComponent::ResetToTeamWaiting()
{
	if (!bEscaping || !ActiveZone.IsValid()) return;

	GetWorld()->GetTimerManager().ClearTimer(CompletionTimerHandle);
	EscapeState = ENF_EscapeState::PausedForTeammate;
	TotalDuration = ActiveZone->GetTeamEscapeDuration();
	RemainingTime = TotalDuration;
	EndServerTime = 0.0;

	PublishProgress();
}

void UNF_EscapeComponent::SwitchToSoloCountdown()
{
	if (!bEscaping || !ActiveZone.IsValid()) return;

	// 팀 탈출 진행도는 폐기하고 단독 탈출 시간을 처음부터 적용한다.
	StartCountdown(ENF_EscapeState::CountingSolo, ActiveZone->GetSoloEscapeDuration());
}

void UNF_EscapeComponent::EvaluateActiveEscape()
{
	if (!HasServerAuthority() ||
		!bEscaping ||
		!ActiveZone.IsValid() ||
		!ActiveRequester.IsValid() ||
		!StartingHolder.IsValid())
	{
		CancelEscape();
		return;
	}

	const FNF_EscapeValidationResult Validation = EvaluateEscapeRequest(
		ActiveZone.Get(), ActiveRequester.Get());

	if (!IsValid(Validation.Holder) ||
		Validation.Holder != StartingHolder.Get() ||
		Validation.Holder->NF_TeamID != EscapingTeamId)
	{
		CancelEscape();
		return;
	}

	switch (Validation.State)
	{
	case ENF_EscapeValidationState::TeamReady:
		if (EscapeState == ENF_EscapeState::PausedForTeammate)
		{
			ResumeWithTeammate();
		}
		else if (EscapeState == ENF_EscapeState::CountingSolo)
		{
			StartCountdown(ENF_EscapeState::CountingWithTeammate, ActiveZone->GetTeamEscapeDuration());
		}
		break;

	case ENF_EscapeValidationState::WaitingForTeammate:
		if (EscapeState == ENF_EscapeState::CountingWithTeammate)
		{
			PauseForTeammate();
		}
		else if (EscapeState == ENF_EscapeState::CountingSolo)
		{
			ResetToTeamWaiting();
		}
		break;

	case ENF_EscapeValidationState::SoloReady:
		if (EscapeState != ENF_EscapeState::CountingSolo)
		{
			SwitchToSoloCountdown();
		}
		break;

	case ENF_EscapeValidationState::Invalid:
	default:
		CancelEscape();
		break;
	}
}

void UNF_EscapeComponent::MonitorEscape()
{
	EvaluateActiveEscape();
}

void UNF_EscapeComponent::CompleteEscape()
{
	EvaluateActiveEscape();
	if (!bEscaping) return;
	if (EscapeState == ENF_EscapeState::PausedForTeammate) return;

	if (EscapeState != ENF_EscapeState::CountingWithTeammate &&
		EscapeState != ENF_EscapeState::CountingSolo)
	{
		CancelEscape();
		return;
	}

	const double Remaining = EndServerTime - GetServerTime();
	if (Remaining > 0.0)
	{
		GetWorld()->GetTimerManager().SetTimer(
			CompletionTimerHandle,
			this,
			&ThisClass::CompleteEscape,
			FMath::Max(0.001f, static_cast<float>(Remaining)),
			false);
		return;
	}

	const int32 WinningTeamId = EscapingTeamId;

	// 성공 콜백에서 매치 정리가 재진입해도 진행 중 상태가 남지 않도록 먼저 해제한다.
	CancelEscape();
	OnEscapeSucceeded.Broadcast(WinningTeamId);
}

void UNF_EscapeComponent::PublishProgress()
{
	ANF_EscapeZone* Zone = ActiveZone.Get();
	if (!IsValid(Zone)) return;

	FNF_EscapeProgress Progress;
	Progress.bInProgress = bEscaping;
	Progress.State = EscapeState;
	Progress.TeamId = EscapingTeamId;
	Progress.TotalDuration = TotalDuration;
	Progress.EndServerTime = EndServerTime;

	if (EscapeState == ENF_EscapeState::PausedForTeammate)
	{
		Progress.bPaused = true;
		Progress.RemainingTime = RemainingTime;
		Progress.EndServerTime = 0.0;
	}
	else
	{
		Progress.bPaused = false;
		const double Remaining = EndServerTime - GetServerTime();
		Progress.RemainingTime = FMath::Max(0.0f, static_cast<float>(Remaining));
	}

	Zone->AuthoritySetProgress(Progress);

	if (ANF_GameState* GameState = GetWorld()->GetGameState<ANF_GameState>())
	{
		GameState->AuthoritySetEscapeProgress(Progress);
	}
}

void UNF_EscapeComponent::BindTeammateDeathEvent()
{
	UnbindTeammateDeathEvent();

	ANF_PlayerState* Teammate = ActiveTeammate.Get();
	if (!IsValid(Teammate)) return;

	UAbilitySystemComponent* ASC = Teammate->GetAbilitySystemComponent();
	if (!IsValid(ASC)) return;

	TeammateASC = ASC;
	TeammateDeathTagHandle = ASC->RegisterGameplayTagEvent(
		NFTag_LifeState::State_Life_Dead,
		EGameplayTagEventType::NewOrRemoved).AddUObject(
		this,
		&ThisClass::HandleTeammateDeathTagChanged);
}

void UNF_EscapeComponent::UnbindTeammateDeathEvent()
{
	UAbilitySystemComponent* ASC = TeammateASC.Get();
	if (IsValid(ASC) && TeammateDeathTagHandle.IsValid())
	{
		ASC->RegisterGameplayTagEvent(
			NFTag_LifeState::State_Life_Dead,
			EGameplayTagEventType::NewOrRemoved).Remove(TeammateDeathTagHandle);
	}

	TeammateDeathTagHandle.Reset();
	TeammateASC.Reset();
}

void UNF_EscapeComponent::HandleTeammateDeathTagChanged(const FGameplayTag Tag, const int32)
{
	if (!HasServerAuthority() || !bEscaping) return;
	if (Tag != NFTag_LifeState::State_Life_Dead) return;

	// 사망 태그의 추가와 제거를 모두 현재 규칙으로 다시 판정한다.
	EvaluateActiveEscape();
}

void UNF_EscapeComponent::CancelEscape()
{
	if (!HasServerAuthority()) return;

	UWorld* World = GetWorld();
	if (IsValid(World))
	{
		World->GetTimerManager().ClearTimer(MonitorTimerHandle);
		World->GetTimerManager().ClearTimer(CompletionTimerHandle);
	}

	UnbindTeammateDeathEvent();

	ANF_EscapeZone* PreviousZone = ActiveZone.Get();
	bEscaping = false;
	EscapeState = ENF_EscapeState::Idle;
	ActiveZone.Reset();
	ActiveRequester.Reset();
	StartingHolder.Reset();
	ActiveTeammate.Reset();
	EscapingTeamId = INDEX_NONE;
	EndServerTime = 0.0;
	TotalDuration = 0.0f;
	RemainingTime = 0.0f;

	const FNF_EscapeProgress EmptyProgress;

	if (IsValid(PreviousZone))
	{
		PreviousZone->AuthoritySetProgress(EmptyProgress);
	}

	if (IsValid(World))
	{
		if (ANF_GameState* GameState = World->GetGameState<ANF_GameState>())
		{
			GameState->AuthoritySetEscapeProgress(EmptyProgress);
		}
	}
}

void UNF_EscapeComponent::HandlePlayerLeaving(ANF_PlayerState* PlayerState, APawn*)
{
	if (!bEscaping || !IsValid(PlayerState)) return;

	// 접속 종료는 사망으로 간주하지 않고 해당 팀의 진행을 취소한다.
	if (PlayerState->NF_TeamID == EscapingTeamId)
	{
		CancelEscape();
	}
}

void UNF_EscapeComponent::HandleRangeExited(ANF_EscapeZone* Zone, ANF_PlayerState* PlayerState)
{
	if (!bEscaping ||
		ActiveZone.Get() != Zone ||
		!IsValid(PlayerState) ||
		PlayerState->NF_TeamID != EscapingTeamId)
	{
		return;
	}

	// 보유자 이탈은 취소, 생존 팀원 이탈은 일시정지로 판정된다.
	EvaluateActiveEscape();
}

void UNF_EscapeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelEscape();
	OnEscapeSucceeded.Clear();
	Super::EndPlay(EndPlayReason);
}
