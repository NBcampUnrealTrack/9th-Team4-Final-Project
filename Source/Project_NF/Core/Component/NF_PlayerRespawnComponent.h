#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/Data/NF_CoreIntegrationTypes.h"
#include "Common/Data/Enum/NF_PlayerPawnState.h"
#include "NF_PlayerRespawnComponent.generated.h"

class AController;
class ANF_GameMode;
class ANF_PlayerState;
class ANF_TeamPlayerStart;
class UNF_PlayerLifeComponent;

enum class ENFPlayerLifeState : uint8;
struct FNFServerTeamIdAssignment;

DECLARE_DELEGATE(FNF_OnInitialTeamSpawnsReady);
DECLARE_DELEGATE_OneParam(FNF_OnInitialTeamSpawnsFailed, const FString&);

/**
 * @owner : 조민웅 | 2026-10-27
 * GameMode에 부착하는 서버 전용 컴포넌트.
 * Pawn 생명주기 상태, 사망 구독, 리스폰 예약과 새 Pawn 생성을 담당한다.
 */
UCLASS(ClassGroup = (NF))
class PROJECT_NF_API UNF_PlayerRespawnComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_PlayerRespawnComponent();

	void BeginInitialTeamSpawns(const TArray<FNFServerTeamIdAssignment>& Assignments, int32 ExpectedPlayers);
	FNF_OnInitialTeamSpawnsReady OnInitialTeamSpawnsReady;
	FNF_OnInitialTeamSpawnsFailed OnInitialTeamSpawnsFailed;

	void RegisterPlayer(ANF_PlayerState* PlayerState);
	void HandlePlayerRestarted(AController* Controller);
	void HandlePlayerLeaving(ANF_PlayerState* PlayerState);

	// 최초 스폰과 리스폰이 같은 팀 지점 예약을 사용한다.
	ANF_TeamPlayerStart* FindTeamPlayerStart(ANF_PlayerState* PlayerState);

	void BindAssignedLifeComponents(
		const TArray<UNF_PlayerLifeComponent*>& LifeComponents);

	void NotifyTeamsReady();
	void LockRespawnsAfterBossDefeat();
	void Shutdown();

	ENF_PlayerPawnState GetPlayerPawnState(
		const ANF_PlayerState* PlayerState) const;

	FNF_EvaluateRespawnPermission EvaluateRespawnPermission;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void TryCompleteInitialTeamSpawns();
	bool TryCollectInitialLifeComponents(TArray<UNF_PlayerLifeComponent*>& OutLifeComponents);
	void StopInitialTeamSpawns();

	bool bInitialTeamSpawnsStarted = false;
	TArray<TWeakObjectPtr<ANF_PlayerState>> PendingInitialSpawnPlayers;
	FTimerHandle InitialSpawnReadyTimerHandle;

	TMap<TWeakObjectPtr<ANF_PlayerState>, ENF_PlayerPawnState> PlayerPawnStates;

	TMap<
		TWeakObjectPtr<ANF_PlayerState>,
		TWeakObjectPtr<UNF_PlayerLifeComponent>> BoundLifeComponents;

	TMap<TWeakObjectPtr<ANF_PlayerState>, FTimerHandle> RespawnTimerHandles;
	TMap<TWeakObjectPtr<ANF_PlayerState>, TWeakObjectPtr<ANF_TeamPlayerStart>> AssignedPlayerStarts;

	bool bTeamsReady = false;
	bool bRespawnLockedByBossDefeat = false;
	bool bStopped = false;

	bool HasServerAuthority() const;
	ANF_GameMode* GetNFGameMode() const;

	bool SetPlayerPawnState(ANF_PlayerState* PlayerState,ENF_PlayerPawnState NewState,double RespawnEndServerTime = 0.0);

	void RemovePlayerPawnState(const ANF_PlayerState* PlayerState);

	void BindPlayerLifeComponent(UNF_PlayerLifeComponent* LifeComponent);
	void UnbindPlayerLifeComponent(ANF_PlayerState* PlayerState);

	UFUNCTION()
	void HandlePlayerLifeStateChanged(
		UNF_PlayerLifeComponent* SourceLifeComponent,
		ENFPlayerLifeState NewState);

	bool CanRespawnPlayer(const ANF_PlayerState* PlayerState, bool bAlreadyScheduled) const;
	void SchedulePlayerRespawn(ANF_PlayerState* PlayerState);
	void ExecutePlayerRespawn(TWeakObjectPtr<ANF_PlayerState> PlayerStateKey);

	void CancelPlayerRespawn(
		ANF_PlayerState* PlayerState,
		bool bMarkEliminated);

	void CancelAllPendingRespawns(bool bMarkEliminated);

	void RetryTeamPendingHealthZeroChecks(int32 TeamId);
};
