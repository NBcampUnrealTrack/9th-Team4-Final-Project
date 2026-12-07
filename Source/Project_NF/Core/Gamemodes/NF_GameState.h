
#pragma once

#include "CoreMinimal.h"
#include "Common/Data/Struct/NF_UINotificationDurations.h"
#include "Common/Data/Struct/NF_MatchState.h"
#include "GameFramework/GameState.h"
#include "Common/Data/Enum/NF_BuildShopType.h"
#include "Common/Data/Enum/NF_NotificationType.h"
#include "Common/Data/Struct/NF_EscapeState.h"
#include "Common/Data/Struct/NF_KeyPublicState.h"
#include "Common/Data/Struct/NF_PlayerRespawnState.h"
#include "Common/Data/Struct/NF_KillFeedEntry.h"

#include "NF_GameState.generated.h"

class ANF_PlayerState;

DECLARE_MULTICAST_DELEGATE_OneParam(FNF_OnMatchStateChanged, FNF_MatchState&);
DECLARE_MULTICAST_DELEGATE_OneParam(FNF_OnKeyPublicStateChanged, const FNF_KeyPublicState&);
DECLARE_MULTICAST_DELEGATE_OneParam(FNF_OnEscapeProgressChanged, const FNF_EscapeProgress&);
DECLARE_MULTICAST_DELEGATE(FNF_OnTeamRosterChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FNF_OnKeyAcquiredAnnouncementReceived, int32);
DECLARE_MULTICAST_DELEGATE_OneParam(FNF_OnNotificationReceived, ENF_NotificationType);
DECLARE_MULTICAST_DELEGATE_OneParam(FNF_OnKillFeedReceived, const FNF_KillFeedEntry&);

UCLASS()
class PROJECT_NF_API ANF_GameState : public AGameState
{
	GENERATED_BODY()

public:
	ANF_GameState();

	const FNF_UINotificationDurations& GetUINotificationDurations() const { return UINotificationDurations; }
	void AuthoritySetUINotificationDurations(const FNF_UINotificationDurations& Durations);

	virtual void AddPlayerState(APlayerState* PlayerState) override;
	virtual void RemovePlayerState(APlayerState* PlayerState) override;

	// 서버와 클라이언트에서 현재 명단 또는 팀 ID 변경 알림
	FNF_OnTeamRosterChanged OnTeamRosterChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool GetPlayerRespawnState(const APlayerState* PlayerState,FNF_PlayerRespawnState& OutState) const;

	// 서버의 RespawnComponent에서 호출
	bool AuthoritySetPlayerRespawnState(APlayerState* PlayerState,ENF_PlayerPawnState NewState,double RespawnEndServerTime = 0.0);

	void AuthorityRemovePlayerRespawnState(const APlayerState* PlayerState);
	void AuthorityClearPlayerRespawnStates();

	UFUNCTION(BlueprintPure, Category = "NF|Match")
	FNF_MatchState GetMatchState() const;

	UFUNCTION(BlueprintPure, Category = "NF|Match")
	ENF_MatchPhase GetMatchPhase() const;

	UFUNCTION(BlueprintPure, Category = "NF|Match")
	double GetRemainingPhaseTime() const;

	UFUNCTION(BlueprintPure, Category = "NF|Match")
	double GetRemainingConclusionTime() const;

	//서버권한으로만 호출
	bool AuthoritySetTimedMatchPhase(ENF_MatchPhase NewPhase,float Duration);
	//제한시간 없는 페이즈용
	bool AuthoritySetUntimedMatchPhase(ENF_MatchPhase NewPhase);
	// 결과 기록과 Finished 전환을 한 번에 수행.
	bool AuthorityFinishMatch(const FNF_MatchResult& Result, float ConclusionDuration);
	
	FNF_OnMatchStateChanged OnMatchStateChanged;

	UFUNCTION(BlueprintPure, Category = "NF|Escape|Key")
	FNF_KeyPublicState GetKeyPublicState() const;

	bool AuthoritySetKeyPublicState(const FNF_KeyPublicState& NewState);

	FNF_OnKeyPublicStateChanged OnKeyPublicStateChanged;

	UFUNCTION(BlueprintPure, Category = "NF|Escape")
	FNF_EscapeProgress GetEscapeProgress() const;

	UFUNCTION(BlueprintPure, Category = "NF|Escape")
	float GetRemainingEscapeTime() const;

	bool AuthoritySetEscapeProgress(const FNF_EscapeProgress& NewProgress);

	FNF_OnEscapeProgressChanged OnEscapeProgressChanged;

	// 각 클라이언트에서 수신한 알림 종류. 문구와 표시 시간은 ViewModel이 NotificationDataAsset에서 찾는다.
	FNF_OnNotificationReceived OnNotificationReceived;

	// 서버에서 호출하여 현재 접속 중인 모든 클라이언트에 알림 전달.
	UFUNCTION(NetMulticast, Reliable)
	void MulticastShowNotification(ENF_NotificationType Type);

	// 클라이언트에서만 호출. 특정 플레이어에게만 보내는 알림(PC ClientRPC 수신 측)을 띄운다.
	void LocalShowNotification(ENF_NotificationType Type);

	// 획득 당시의 팀 ID를 전달하여 각 로컬 ViewModel에서 문구를 선택한다.
	FNF_OnKeyAcquiredAnnouncementReceived OnKeyAcquiredAnnouncementReceived;

	UFUNCTION(NetMulticast, Reliable)
	void MulticastShowKeyAcquiredAnnouncement(int32 AcquiredTeamId);

	// 수신한 처치 정보를 각 로컬 ViewModel에서 구독한다.
	FNF_OnKillFeedReceived OnKillFeedReceived;

	// 서버의 사망 확정 처리에서 한 번 호출한다.
	void AuthorityPublishKillFeed(
		const ANF_PlayerState* Killer, const ANF_PlayerState* Victim, const ANF_PlayerState* Assist);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Replicated)
	FNF_UINotificationDurations UINotificationDurations;

	UFUNCTION(NetMulticast, Reliable)
	void MulticastReceiveKillFeed(const FNF_KillFeedEntry& Entry);

	void HandlePlayerTeamChanged();

	UPROPERTY(Replicated)
	TArray<FNF_PlayerRespawnState> PlayerRespawnStates;

	UPROPERTY(ReplicatedUsing = OnRep_NFMatchState)
	FNF_MatchState NF_MatchState;

	UPROPERTY(ReplicatedUsing = OnRep_KeyPublicState)
	FNF_KeyPublicState KeyPublicState;

	UPROPERTY(ReplicatedUsing = OnRep_EscapeProgress)
	FNF_EscapeProgress EscapeProgress;

	UFUNCTION()
	void OnRep_KeyPublicState();

	UFUNCTION()
	void OnRep_EscapeProgress();
	
	UFUNCTION()
	void OnRep_NFMatchState();
	
	void BroadcastMatchStateChanged();
	
#pragma region BuildSystem
public:
	//현재 페이즈에서 해당 빌드상점이 허용되는지 조회 (사망여부에 따른 상점이용제한은 태그를 사용해 구현할 것)
	UFUNCTION(BlueprintPure, Category = "NF|Match|Build")
	bool IsBuildShopAllowed(ENF_BuildShopType ShopType) const;
#pragma endregion
};
