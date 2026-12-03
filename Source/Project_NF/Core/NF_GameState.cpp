#include "Core/NF_GameState.h"

#include "NF_BuildShopAccessPolicy.h"
#include "Net/UnrealNetwork.h"
#include "Player/State/NF_PlayerState.h"

ANF_GameState::ANF_GameState()
{
	bReplicates = true;
}

void ANF_GameState::AuthoritySetUINotificationDurations(const FNF_UINotificationDurations& Durations)
{
	if (!HasAuthority()) return;
	UINotificationDurations.KillFeed = FMath::Max(0.1f, Durations.KillFeed);
	UINotificationDurations.PhaseNotification = FMath::Max(0.1f, Durations.PhaseNotification);
	UINotificationDurations.EscapeAnnouncement = FMath::Max(0.1f, Durations.EscapeAnnouncement);
}

void ANF_GameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(ANF_GameState, UINotificationDurations, COND_InitialOnly);
	DOREPLIFETIME(ANF_GameState, NF_MatchState);
	DOREPLIFETIME(ANF_GameState, KeyPublicState);
	DOREPLIFETIME(ANF_GameState, EscapeProgress);
	DOREPLIFETIME(ANF_GameState, PlayerRespawnStates);
}

void ANF_GameState::AddPlayerState(APlayerState* PlayerState)
{
	Super::AddPlayerState(PlayerState);

	ANF_PlayerState* NFPlayerState = Cast<ANF_PlayerState>(PlayerState);
	if (IsValid(NFPlayerState) && PlayerArray.Contains(PlayerState))
	{
		// PlayerState 담당이 제공하는 팀 변경 알림. 중복 구독을 방지한다.
		NFPlayerState->OnTeamIDChanged.RemoveAll(this);
		NFPlayerState->OnTeamIDChanged.AddUObject(this, &ThisClass::HandlePlayerTeamChanged);
	}

	OnTeamRosterChanged.Broadcast();
}

void ANF_GameState::RemovePlayerState(APlayerState* PlayerState)
{
	ANF_PlayerState* NFPlayerState = Cast<ANF_PlayerState>(PlayerState);
	if (IsValid(NFPlayerState))
	{
		NFPlayerState->OnTeamIDChanged.RemoveAll(this);
	}

	AuthorityRemovePlayerRespawnState(PlayerState);
	Super::RemovePlayerState(PlayerState);
	OnTeamRosterChanged.Broadcast();
}

bool ANF_GameState::GetPlayerRespawnState(const APlayerState* PlayerState,FNF_PlayerRespawnState& OutState) const
{
	OutState = FNF_PlayerRespawnState();
	if (!IsValid(PlayerState))return false;

	const FNF_PlayerRespawnState* FoundState = 
		PlayerRespawnStates.FindByPredicate([PlayerState](const FNF_PlayerRespawnState& Entry)
		{
			return Entry.PlayerState.Get() == PlayerState;
		});

	if (FoundState == nullptr)return false;
	OutState = *FoundState;
	return true;
}

bool ANF_GameState::AuthoritySetPlayerRespawnState(APlayerState* PlayerState,ENF_PlayerPawnState NewState,double RespawnEndServerTime)
{
	if (!HasAuthority() || !IsValid(PlayerState)) return false;
	if (PlayerState->GetWorld() != GetWorld()) return false;
	if (!FMath::IsFinite(RespawnEndServerTime)) return false;

	double NewEndServerTime = 0.0;
	if (NewState == ENF_PlayerPawnState::RespawnPending)
	{
		NewEndServerTime = RespawnEndServerTime;
	}

	FNF_PlayerRespawnState* Entry = 
		PlayerRespawnStates.FindByPredicate([PlayerState](const FNF_PlayerRespawnState& State)
		{
			return State.PlayerState.Get() == PlayerState;
		});

	if (Entry == nullptr)
	{
		const int32 NewIndex = PlayerRespawnStates.AddDefaulted();
		Entry = &PlayerRespawnStates[NewIndex];
		Entry->PlayerState = PlayerState;
	}
	else if (Entry->PawnState == NewState &&Entry->RespawnEndServerTime == NewEndServerTime) {return true;}

	Entry->PawnState = NewState;
	Entry->RespawnEndServerTime = NewEndServerTime;
	ForceNetUpdate();
	return true;
}

void ANF_GameState::AuthorityRemovePlayerRespawnState(const APlayerState* PlayerState)
{
	if (!HasAuthority() || PlayerState == nullptr) return;

	const int32 RemovedCount = 
		PlayerRespawnStates.RemoveAll([PlayerState](const FNF_PlayerRespawnState& Entry)
		{
			return Entry.PlayerState.Get() == PlayerState;
		});

	if (RemovedCount > 0)
	{
		ForceNetUpdate();
	}
}

void ANF_GameState::AuthorityClearPlayerRespawnStates()
{
	if (!HasAuthority() || PlayerRespawnStates.IsEmpty()) return;

	PlayerRespawnStates.Reset();
	ForceNetUpdate();
}

void ANF_GameState::HandlePlayerTeamChanged()
{
	OnTeamRosterChanged.Broadcast();
}

void ANF_GameState::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const TObjectPtr<APlayerState>& PlayerState : PlayerArray)
	{
		ANF_PlayerState* NFPlayerState = Cast<ANF_PlayerState>(PlayerState.Get());
		if (IsValid(NFPlayerState))
		{
			NFPlayerState->OnTeamIDChanged.RemoveAll(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

FNF_MatchState ANF_GameState::GetMatchState() const
{
	return NF_MatchState;
}

ENF_MatchPhase ANF_GameState::GetMatchPhase() const
{
	return NF_MatchState.Phase;
}

double ANF_GameState::GetRemainingPhaseTime() const
{
	if (NF_MatchState.bHasTimeLimit == false) { return 0.0; }

	return FMath::Max(0.0, NF_MatchState.PhaseEndServerTime - GetServerWorldTimeSeconds());
}

double ANF_GameState::GetRemainingConclusionTime() const
{
	if (NF_MatchState.Phase != ENF_MatchPhase::Finished || NF_MatchState.ConclusionEndServerTime <= 0.0) {return 0.0;}

	return FMath::Max(0.0, NF_MatchState.ConclusionEndServerTime - GetServerWorldTimeSeconds());
}

bool ANF_GameState::AuthoritySetTimedMatchPhase(ENF_MatchPhase NewPhase,float Duration)
{
	if (!HasAuthority()) { return false; }

	//제한시간이 없는 페이즈는 AuthoritySetUntimedMatchPhase() 사용
	if (Duration <= 0.0f) { return false; }

	NF_MatchState.Phase = NewPhase;
	NF_MatchState.bHasTimeLimit = true;
	NF_MatchState.PhaseEndServerTime = GetServerWorldTimeSeconds() + Duration;
	NF_MatchState.ConclusionEndServerTime = 0.0;

	BroadcastMatchStateChanged();
	ForceNetUpdate();

	return true;
}

bool ANF_GameState::AuthoritySetUntimedMatchPhase(ENF_MatchPhase NewPhase)
{
	if (!HasAuthority()) { return false; }

	NF_MatchState.Phase = NewPhase;
	NF_MatchState.bHasTimeLimit = false;
	NF_MatchState.PhaseEndServerTime = 0.0;
	NF_MatchState.ConclusionEndServerTime = 0.0;

	BroadcastMatchStateChanged();
	ForceNetUpdate();

	return true;
}

bool ANF_GameState::AuthorityFinishMatch(const FNF_MatchResult& Result, const float ConclusionDuration)
{
	if (!HasAuthority()){return false;}
	if (!FMath::IsFinite(ConclusionDuration) || ConclusionDuration <= 0.0f){return false;}

	if (NF_MatchState.Result.Outcome != ENF_MatchOutcome::None){return false;}

	if (Result.Outcome == ENF_MatchOutcome::None ||Result.EndReason == ENF_MatchEndReason::None){return false;}

	if (Result.Outcome == ENF_MatchOutcome::Victory)
	{
		if (Result.WinningTeamId <= 0 ||Result.EndReason != ENF_MatchEndReason::EscapeSucceeded){return false;}
	}
	else if (Result.Outcome == ENF_MatchOutcome::Aborted)
	{
		if (Result.WinningTeamId != INDEX_NONE ||Result.EndReason == ENF_MatchEndReason::EscapeSucceeded){return false;}
	}

	NF_MatchState.Result = Result;
	NF_MatchState.Phase = ENF_MatchPhase::Finished;
	NF_MatchState.bHasTimeLimit = false;
	NF_MatchState.PhaseEndServerTime = 0.0;
	NF_MatchState.ConclusionEndServerTime = GetServerWorldTimeSeconds() + ConclusionDuration;

	BroadcastMatchStateChanged();
	ForceNetUpdate();

	return true;
}

bool ANF_GameState::IsBuildShopAllowed(ENF_BuildShopType ShopType) const
{
	return FNF_BuildShopAccessPolicy::IsShopAllowed(NF_MatchState.Phase,ShopType);
}

void ANF_GameState::OnRep_NFMatchState()
{
	BroadcastMatchStateChanged();
}

void ANF_GameState::BroadcastMatchStateChanged()
{
	OnMatchStateChanged.Broadcast(NF_MatchState);
}

FNF_KeyPublicState ANF_GameState::GetKeyPublicState() const
{
	return KeyPublicState;
}

bool ANF_GameState::AuthoritySetKeyPublicState(const FNF_KeyPublicState& NewState)
{
	if (!HasAuthority()) { return false; }

	switch (NewState.State)
	{
	case ENF_KeyState::Held:
		if (!IsValid(NewState.Holder) || NewState.Holder->GetWorld() != GetWorld()) { return false; }
		break;
		
	case ENF_KeyState::Unassigned:
	case ENF_KeyState::Dropped:
	case ENF_KeyState::Removed:
		if (NewState.Holder != nullptr) { return false; }
		break;
		
	default:
		return false;
	}

	if (KeyPublicState.State == NewState.State && KeyPublicState.Holder == NewState.Holder) { return true; }

	// Delegate 호출 중 상태 변경이 재진입해도 획득 팀과 문구를 유지하도록 미리 확정한다.
	int32 AcquiredTeamId = INDEX_NONE;
	FText AnnouncementMessage;
	if (GetMatchPhase() == ENF_MatchPhase::Escape)
	{
		switch (NewState.State)
		{
		case ENF_KeyState::Held:
			AcquiredTeamId = NewState.Holder->NF_TeamID;
			break;
			
		case ENF_KeyState::Dropped:
			AnnouncementMessage = NSLOCTEXT("NFGameFlow", "KeyDropped", "탈출 열쇠가 바닥에 떨어졌습니다.");
			break;
			
		case ENF_KeyState::Unassigned:
		case ENF_KeyState::Removed:
		default:
			break;
		}
	}

	KeyPublicState = NewState;
	const FNF_KeyPublicState PublishedState = KeyPublicState;

	// 아래 Delegate에서 재진입하기 전에 확정된 변경 알림을 발행한다.
	if (AcquiredTeamId > 0)
	{
		MulticastShowKeyAcquiredAnnouncement(AcquiredTeamId);
	}
	if (!AnnouncementMessage.IsEmpty())
	{
		MulticastShowAnnouncement(AnnouncementMessage, UINotificationDurations.EscapeAnnouncement);
	}

	OnKeyPublicStateChanged.Broadcast(PublishedState);
	ForceNetUpdate();
	return true;
}

void ANF_GameState::OnRep_KeyPublicState()
{
	const FNF_KeyPublicState PublishedState = KeyPublicState;
	OnKeyPublicStateChanged.Broadcast(PublishedState);
}

FNF_EscapeProgress ANF_GameState::GetEscapeProgress() const
{
	return EscapeProgress;
}

float ANF_GameState::GetRemainingEscapeTime() const
{
	if (!EscapeProgress.bInProgress) {return 0.0f;}

	if (EscapeProgress.bPaused)
	{
		return FMath::Max(0.0f, EscapeProgress.RemainingTime);
	}

	const double RemainingTime = EscapeProgress.EndServerTime - GetServerWorldTimeSeconds();
	return FMath::Max(0.0f, static_cast<float>(RemainingTime));
}

bool ANF_GameState::AuthoritySetEscapeProgress(const FNF_EscapeProgress& NewProgress)
{
	if (!HasAuthority()) {return false;}

	EscapeProgress = NewProgress;
	OnEscapeProgressChanged.Broadcast(EscapeProgress);
	ForceNetUpdate();
	return true;
}

void ANF_GameState::OnRep_EscapeProgress()
{
	OnEscapeProgressChanged.Broadcast(EscapeProgress);
}

void ANF_GameState::MulticastShowAnnouncement_Implementation(const FText& Message, const float Duration)
{
	LocalShowAnnouncement(Message, Duration);
}

void ANF_GameState::LocalShowAnnouncement(const FText& Message, const float Duration)
{
	if (GetNetMode() == NM_DedicatedServer) return;

	if (Message.IsEmpty()) return;

	OnAnnouncementReceived.Broadcast(Message, FMath::Max(0.1f, Duration));
}

void ANF_GameState::MulticastShowKeyAcquiredAnnouncement_Implementation(int32 AcquiredTeamId)
{
	if (GetNetMode() == NM_DedicatedServer || AcquiredTeamId <= 0) return;

	OnKeyAcquiredAnnouncementReceived.Broadcast(AcquiredTeamId);
}

void ANF_GameState::AuthorityPublishKillFeed(
	const ANF_PlayerState* Killer, const ANF_PlayerState* Victim,  const ANF_PlayerState* Assist)
{
	if (!HasAuthority()) return;
	if (!IsValid(Killer) || !IsValid(Victim)) return;
	if (Killer == Victim) return;
	if (Killer->GetNFTeamID() == Victim->GetNFTeamID()) return;
	
	FNF_KillFeedEntry Entry;
	Entry.KillerTeamId = Killer->GetNFTeamID();
	Entry.KillerName = Killer->GetPlayerName();
	Entry.KillerPlayerId = Killer->GetPlayerId();
	Entry.VictimTeamId = Victim->GetNFTeamID();
	Entry.VictimName = Victim->GetPlayerName();
	Entry.VictimPlayerId = Victim->GetPlayerId();
	
	if (IsValid(Assist))
	{
		Entry.AssistName = Assist->GetPlayerName();
		Entry.AssistTeamId = Assist->GetNFTeamID();
	}
	
	MulticastReceiveKillFeed(Entry);
}

void ANF_GameState::MulticastReceiveKillFeed_Implementation(const FNF_KillFeedEntry& Entry)
{
	OnKillFeedReceived.Broadcast(Entry);
}
