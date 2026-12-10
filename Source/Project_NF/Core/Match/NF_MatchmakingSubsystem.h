// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Common/Data/Struct/NF_MatchResult.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "NF_MatchRules.h"
#include "NF_MatchmakingSubsystem.generated.h"

USTRUCT(BlueprintType)
struct FNFMatchQueueEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FName QueueId;

	UPROPERTY(BlueprintReadOnly)
	FString PartyId;

	UPROPERTY(BlueprintReadOnly)
	FString PartyLeaderId;

	UPROPERTY(BlueprintReadOnly)
	TArray<FString> PlayerIds;

	UPROPERTY(BlueprintReadOnly)
	TArray<FDateTime> QueueJoinTimes;
};

class FNFSteamServerBrowser;
class FNFServerDirectoryQuery;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNFMatchStateChanged, ENFMatchState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FNFQueueCountChanged, int32, PlayerCount, int32, RequiredPlayers);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNFMatchmakingFailed, const FString&, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNFMatchCompleted, const FNF_MatchResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNFMatchCleanupFinished, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNFMatchTeamsAssigned, const TArray<FNFMatchTeamAssignment>&, Teams);

/** Local matchmaking coordinator backed by a Steam OSS lobby session. */
UCLASS()
class UNF_MatchmakingSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Party")
	bool CreateParty(const FString& LeaderId, FString& OutPartyId);

	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Party")
	bool JoinParty(const FString& PartyId, const FString& PlayerId);

	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Party")
	bool InviteFriendToParty(const FString& FriendSteamId);

	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Party")
	bool LeaveParty(const FString& PlayerId);

	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Queue")
	bool StartMatchmaking(const FString& PlayerId);

	/** Starts matchmaking in a registered queue. Existing callers continue to use the default queue above. */
	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Queue")
	bool StartMatchmakingInQueue(const FString& PlayerId, FName QueueId);

	/** Adds or replaces a queue definition. Each client build must register the same definition for its QueueId. */
	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Queue")
	bool RegisterMatchQueueDefinition(const FNFMatchQueueDefinition& Definition);

	UFUNCTION(BlueprintPure, Category = "Matchmaking|Queue")
	TArray<FNFMatchQueueDefinition> GetAvailableMatchQueues() const;

	UFUNCTION(BlueprintPure, Category = "Matchmaking|Queue")
	FName GetCurrentQueueId() const { return ActiveQueueDefinition.QueueId; }

	/**
	 * 매칭 UI에서 고른 큐(standard_8 / duo_4 / duel_2). StartLocalMatchmaking()이 이 큐로 매칭을 시작한다.
	 * 대기열에 들어가 있지 않을 때만 바꿀 수 있다. GameInstance에 남으므로 경기 후 로비로 돌아와도 유지된다.
	 */
	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Queue")
	bool SetSelectedMatchQueue(FName QueueId);

	UFUNCTION(BlueprintPure, Category = "Matchmaking|Queue")
	FName GetSelectedMatchQueueId() const { return SelectedQueueId; }

	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Queue")
	void CancelMatchmaking(const FString& PlayerId);

	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Queue")
	bool StartLocalMatchmaking();

	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Queue")
	bool StartLocalMatchmakingInQueue(FName QueueId);

	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Queue")
	void CancelLocalMatchmaking();

	/** Synchronizes the local playtest lobby's server-owned queue state. */
	void UpdateLocalLobbyState(bool bQueued, int32 PlayerCount, const FString& MatchMapPackageName);

	/** Lobby owner publishes the allocated server endpoint; every member travels after reading it. */
	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Server")
	bool HandleDedicatedServerReady(const FString& ConnectAddress);

	/** Roster cached on this client from the Steam lobby's team assignment. */
	bool GetPendingMatchTeams(TArray<FNFMatchTeamAssignment>& OutTeams) const;
	FString GetLocalMatchPlayerId() const;
	bool HasDedicatedServerAllocation() const { return !PendingDedicatedServerAddress.IsEmpty(); }
	void HandleDedicatedMatchAborted(const FString& Reason);
	void HandleDedicatedMatchCompleted(const FNF_MatchResult& Result);

	/** Accepts a confirmed result from either the return button or the server RPC. */
	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Result")
	bool RequestReturnToMatchmaking(const FNF_MatchResult& Result);

	/** Combine with the existing Ended/Canceled check when enabling the start button. */
	UFUNCTION(BlueprintPure, Category = "Matchmaking|Result")
	bool IsReadyForMatchmakingAfterReturn() const;

	UFUNCTION(BlueprintPure, Category = "Matchmaking|Result")
	FNF_MatchResult GetLastMatchResult() const { return LastMatchResult; }

	/**
	 * 경기를 마치고 로비로 돌아온 직후 한 번만 true를 돌려주고 표시를 지운다.
	 * 로비 연출 카메라가 이 값으로 진입 인트로를 건너뛸지 정한다.
	 */
	bool ConsumeReturnedFromMatch();

	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Result")
	void RetryCompletedMatchCleanup();

	UFUNCTION(BlueprintPure, Category = "Matchmaking|Result")
	bool IsMatchCleanupPending() const { return bCompletionCleanupPending; }

	UPROPERTY(BlueprintAssignable, Category = "Matchmaking|Result")
	FNFMatchCompleted OnMatchCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Matchmaking|Result")
	FNFMatchCleanupFinished OnMatchCleanupFinished;

	UFUNCTION(BlueprintPure, Category = "Matchmaking")
	ENFMatchState GetMatchState() const { return MatchState; }

	UFUNCTION(BlueprintPure, Category = "Matchmaking|Queue")
	int32 GetQueuedPlayerCount() const { return QueuedPlayerCount; }

	UFUNCTION(BlueprintPure, Category = "Matchmaking|Queue")
	int32 GetQueueElapsedSeconds() const;

	UPROPERTY(BlueprintAssignable, Category = "Matchmaking")
	FNFMatchStateChanged OnMatchStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Matchmaking|Queue")
	FNFQueueCountChanged OnQueueCountChanged;

	UPROPERTY(BlueprintAssignable, Category = "Matchmaking")
	FNFMatchmakingFailed OnMatchmakingFailed;

	UPROPERTY(BlueprintAssignable, Category = "Matchmaking")
	FNFMatchTeamsAssigned OnMatchTeamsAssigned;

	/** 콘솔 NF.FindSteamServers [큐]: 매칭 없이 Steam 서버 목록 검색만 해서 로그로 보여 준다(서버 등록 확인용). */
	void DebugFindSteamServers(FName QueueId);

	/**
	 * 서버와 게임 버전(DefaultGame.ini의 ProjectVersion)이 달라 접속이 거절되었는지.
	 * 거절되면 엔진이 기본 맵(타이틀)으로 돌려보내고, 타이틀이 이 값을 보고 안내 창을 띄운 뒤 게임을 종료한다.
	 */
	bool HasVersionMismatch() const { return bVersionMismatch; }

private:
	/** 서버가 다른 버전이라며 접속을 거절했을 때(엔진 OutdatedClient/OutdatedServer). 매칭을 정리하고 타이틀 종료를 예약한다. */
	void HandleVersionMismatch(const FString& Error);
	bool bVersionMismatch = false;

	bool TickServerHandoff(float DeltaTime);
	void FailServerHandoff(const FString& Reason);
	FTSTicker::FDelegateHandle ServerHandoffTicker;
	FDelegateHandle HandoffNetworkFailureHandle;
	FDelegateHandle HandoffTravelFailureHandle;
	double ServerHandoffDeadline = 0.0;
	bool bServerTravelRequested = false;
	FString ConfiguredServerAddress;
	/**
	 * 큐별 서버 주소 목록. 각 서버는 해당 큐의 BP GameMode로 미리 실행되어 있어야 한다(Scripts/RunDedicatedServers.ps1).
	 * 거절되면 같은 큐의 다음 주소로 넘어간다.
	 * standard_8은 [NF.Matchmaking] DedicatedServerAddresses(없으면 DedicatedServerAddress / -NFServerAddress=),
	 * 그 밖의 큐는 [NF.Matchmaking] ServerAddresses_<QueueId>(예: ServerAddresses_duo_4)에서 읽는다.
	 */
	TMap<FName, TArray<FString>> ServerAddressesByQueue;
	/**
	 * 지금 매칭 중인 큐(ActiveQueueDefinition)의 서버 주소 목록. 없으면 빈 배열.
	 * 방장이 Steam 서버 목록을 검색한 뒤에는 그 결과(핑 순) + 설정 주소(중복 제외)를 돌려준다.
	 */
	const TArray<FString>& GetActiveQueueServerAddresses() const;
	void LoadServerAddressesByQueue();

	/**
	 * Steam 서버 목록 검색(방장만). 데디 서버가 등록한 "nf-<큐>-r<룰>-idle" 태그로 빈 서버를 찾는다.
	 * 다음에 게시할 시도 번호를 받아, 목록이 준비되면 true. 검색 중이면 false(다음 Tick에 다시 부른다).
	 * 결과가 없거나 Steam을 못 쓰면 설정 주소 목록만으로 준비된다.
	 */
	bool PrepareServerCandidates(int32 NextAttempt);
	void ResetServerCandidates();
	enum class EServerCandidateState : uint8 { None, Searching, Ready };
	EServerCandidateState ServerCandidateState = EServerCandidateState::None;
	TArray<FString> ServerCandidates;
	/** ServerCandidates[0]을 게시한 시도 번호. 시도 번호 - 이 값 = 목록 인덱스. */
	int32 ServerCandidateBaseAttempt = 0;
	double ServerSearchStartTime = 0.0;
	/** 빈 서버를 못 찾았을 때 다음 Steam 검색을 시작할 시각(0이면 바로 시작). */
	double NextServerSearchTime = 0.0;
	TSharedPtr<FNFSteamServerBrowser> SteamServerBrowser;
	/** 외부 서버 명부 조회([NF.Matchmaking] ServerDirectoryUrl이 있으면 Steam 서버 목록 대신 쓴다). */
	TSharedPtr<FNFServerDirectoryQuery> ServerDirectoryQuery;
	bool bSearchingServerDirectory = false;
	/** [NF.Matchmaking] bUseSteamServerBrowser: Steam 서버 목록 사용(명부가 없거나 명부 조회가 실패했을 때) / SteamServerSearchSeconds: 검색 한 번(명부·Steam 목록)의 제한시간 */
	bool bUseSteamServerBrowser = true;
	double SteamServerSearchSeconds = 6.0;
	/** [NF.Matchmaking] SteamServerRetrySeconds: 빈 서버가 없거나 검색할 수 없으면 이만큼 쉬고 다시 검색한다(서버 재시작·재등록 대기). */
	double SteamServerRetrySeconds = 3.0;
	/** Explicit -NFServerAddress= for this client only (not published to the lobby). Only its host is used. */
	FString LocalOverrideServerAddress;
	/** 이 클라이언트가 거절당한 서버 시도 번호. 방장이 다음 번호를 게시할 때까지 재접속하지 않는다. */
	int32 FailedServerAttempt = INDEX_NONE;
	/** 방장이 다음 서버 시도를 게시할 수 있는 시각(모든 서버가 사용 중이면 잠시 쉰다). */
	double NextServerAttemptTime = 0.0;
	/** 현재 서버로 접속을 시작한 시각. 응답 없는 서버를 감지하는 데 쓴다. */
	double ServerConnectStartTime = 0.0;
	void HandleServerConnectFailure(UWorld* FailedWorld, const FString& Error, bool bPendingConnection);
	bool PublishServerAttempt(uint64 LobbyId, int32 Attempt);
	void ResetStateForMatchReturn();
	bool TickCompletedMatchCleanup(float DeltaTime);
	FTSTicker::FDelegateHandle CompletionCleanupTicker;
	UPROPERTY(Transient)
	FNF_MatchResult LastMatchResult;
	bool bCompletionHandled = false;
	/** 경기 종료 후 로비로 이동을 요청했고 아직 로비가 그 사실을 읽지 않았다. */
	bool bReturnedFromMatch = false;
	bool bCompletionCleanupPending = false;
	bool bCompletionCleanupFailed = false;
	int32 CompletionCleanupAttempts = 0;
	double NextCompletionCleanupAttempt = 0.0;
	struct FPartyRecord
	{
		FString PartyId;
		FString LeaderId;
		TArray<FString> Members;
	};

	void SetMatchState(ENFMatchState NewState);
	void RecalculateQueue();
	void HandleQueueTimeout();
	void HandleFindSessionsComplete(bool bWasSuccessful);
	void HandleSessionInviteAccepted(const bool bWasSuccessful, const int32 LocalUserNum, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& InviteResult);
	void HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful);
	void HandleJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
	void HandleDestroySessionComplete(FName SessionName, bool bWasSuccessful);
	void HandleLobbyMemberJoined(FName SessionName, const FUniqueNetId& MemberId);
	void HandleLobbyMemberLeft(FName SessionName, const FUniqueNetId& MemberId, EOnSessionParticipantLeftReason Reason);
	void BeginLobbySearchOrCreate();
	void RefreshLobbyPlayerCount();
	// Steam이 넘겨준 현재 로비 소유자를 반영한다. 로컬이 새 소유자가 되면 방장 역할을 이어받는다.
	void SyncMatchLobbyOwner(uint64 LobbyId);
	void InvitePartyMembersToMatchLobby();
	void RefreshPartyRoster();
	void HandleSessionFailure(const FUniqueNetId& PlayerId, ESessionFailure::Type FailureType);
	void HandlePostLoadMap(UWorld* LoadedWorld);
	void CleanupSession();
	void CancelWholeQueuedParty(const FString& PlayerId);
	FString MakeLocalPlayerId() const;
	void PublishCurrentLobbyMemberData(FName SessionName, const FString& QueueStartUtc = FString());
	void PublishMatchTeamsAssigned(const TArray<FNFMatchTeamAssignment>& Teams);

	TMap<FString, FPartyRecord> Parties;
	TMap<FString, FString> PlayerToParty;
	TArray<FNFMatchQueueEntry> QueueEntries;
	TMap<FName, FNFMatchQueueDefinition> MatchQueueDefinitions;
	FNFMatchQueueDefinition ActiveQueueDefinition;
	/** 매칭 UI에서 고른 큐. */
	FName SelectedQueueId = NF_MatchRules::DefaultQueueId;
	TMap<FString, FString> PlayerPartyId;
	TMap<FString, FString> PlayerPartyLeaderId;
	TMap<FString, FDateTime> PlayerQueueJoinTime;

	TSharedPtr<IOnlineSession, ESPMode::ThreadSafe> SessionInterface;
	TSharedPtr<FOnlineSessionSearch> SessionSearch;
	FDelegateHandle FindSessionsCompleteHandle;
	FDelegateHandle CreateSessionCompleteHandle;
	FDelegateHandle JoinSessionCompleteHandle;
	FDelegateHandle DestroySessionCompleteHandle;
	FDelegateHandle SessionParticipantJoinedHandle;
	FDelegateHandle SessionParticipantLeftHandle;
	FDelegateHandle SessionFailureHandle;
	FDelegateHandle SessionUserInviteAcceptedHandle;
	FDelegateHandle PostLoadMapHandle;
	FTimerHandle QueueTimeoutTimerHandle;
	FTimerHandle LobbyRefreshTimerHandle;
	FTimerHandle PartyRefreshTimerHandle;
	FTimerHandle LobbySearchRetryTimerHandle;
	FDateTime QueueDeadline;
	FString LocalPartyId;
	FString LobbyOwnerId;
	FString PendingPartyId;
	FString PendingPartyLeaderId;
	FString PendingDedicatedServerAddress;
	/** Match map announced by the local playtest lobby server (empty until received; DevLevel is assumed). */
	FString LocalMatchMapPackageName;
	TArray<FNFMatchTeamAssignment> PendingMatchTeams;
	FString MatchQueueStartUtc;
	TMap<FString, FString> MatchMemberPartyIds;
	TSet<FString> PreviousMatchMembers;
	int32 QueuedPlayerCount = 0;
	ENFMatchState MatchState = ENFMatchState::Ended;
	bool bCreateSessionInFlight = false;
	bool bIsLobbyLeader = false;
	bool bMatchLobbyAdmissionClosed = false;
	bool bTeamsAssigned = false;
	bool bJoiningPartyMatchInvite = false;
	int32 SearchRetryCount = 0;

	/**
	 * 로비 합치기. 거의 동시에 매칭을 누르면 서로의 로비가 검색되기 전에 각자 로비를 만들어 2/8, 6/8처럼 갈린다.
	 * 대기 중인 솔로 플레이어는 몇 초마다 같은 큐의 다른 로비를 검색해, 더 큰 로비(같으면 로비 ID가 작은 쪽)로 옮겨 간다.
	 * Steam 파티로 들어온 플레이어는 파티원이 같이 움직여야 하므로 옮기지 않고, 다른 솔로들이 모여 오기를 기다린다.
	 */
	void TryStartLobbyMergeSearch();
	void HandleLobbyMergeSearchComplete(bool bWasSuccessful);
	void ResetLobbyMergeState();
	TSharedPtr<FOnlineSessionSearch> MergeSearch;
	FDelegateHandle MergeFindSessionsCompleteHandle;
	/** 옮겨 갈 로비. 지금 로비를 나간 뒤(DestroySession 완료) 여기에 참가한다. */
	TSharedPtr<FOnlineSessionSearchResult> PendingMergeTarget;
	double NextLobbyMergeSearchTime = 0.0;
	bool bMovingToMergeLobby = false;

	/**
	 * Steam OSS는 로비 검색을 한 번에 하나만 돌리고, 로비 검색은 취소할 수도 없다(CancelFindSessions는 결과만 버리고 작업은 계속 돈다).
	 * 돌고 있는 검색이 있을 때 FindSessions를 부르면 새 검색은 무시된 채 true만 돌아오고, 이전 검색이 끝나며 모든 완료 핸들러를 부른다.
	 * 그래서 매칭 취소(타임아웃 포함) 직후 다시 매칭하면 검색 결과를 못 받아 각자 로비를 만들었다.
	 * 결과를 버린 검색은 여기 두고, 이 검색들이 Steam에서 끝날 때까지 새 검색을 시작하지 않는다.
	 */
	TArray<TSharedPtr<FOnlineSessionSearch>> AbandonedSearches;
	/** 결과를 더 쓰지 않을 검색을 넘겨받아 비운다. 아직 돌고 있으면 AbandonedSearches에 남긴다. */
	void AbandonSearch(TSharedPtr<FOnlineSessionSearch>& Search);
	/** 이 클라이언트가 시작한 로비 검색 중 Steam에서 아직 돌고 있는 것이 있는지. */
	bool IsLobbySearchInFlight();
};
