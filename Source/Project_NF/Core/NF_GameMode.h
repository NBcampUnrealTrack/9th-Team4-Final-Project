#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "Core/NF_CoreIntegrationTypes.h"
#include "Data/Enum/NF_PlayerPawnState.h"
#include "Data/Struct/NF_EscapeState.h"
#include "Data/Struct/NF_MatchResult.h"


#include "NF_GameMode.generated.h"


class UNF_MatchResultComponent;
class ANF_BuildShopZone;
class UNF_GameModeDataAsset;
class ANF_GameState;
class APlayerController;
class ANF_PlayerState;
class ANF_BossBase;
class ANF_PlayerController;
class ANF_EscapeZone;
class UNF_EscapeComponent;
class UNF_EscapeKeyComponent;
class UNF_BuildReadyComponent;
class UNF_MatchDepartureComponent;
class UNF_BossEncounterComponent;
class UNF_BossResolutionComponent;
class UNF_BossContributionRewardComponent;
class UNF_PlayerRespawnComponent;

struct FNFServerTeamIdAssignment;
struct FNF_BossDefeatResult;
struct FNF_KeyPublicState;

UCLASS()
class PROJECT_NF_API ANF_GameMode : public AGameMode
{
	GENERATED_BODY()

public:
	ANF_GameMode();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void RestartPlayer(AController* NewPlayer) override;

private:
	UPROPERTY(EditDefaultsOnly, Category = "NF|Match|Escape")
	TObjectPtr<UNF_GameModeDataAsset> NF_GameModeDataAsset;
	
#pragma region component
public:
	UNF_BuildReadyComponent* GetBuildReadyComponent() const;
	UNF_BossEncounterComponent* GetBossEncounterComponent() const;
	UNF_BossResolutionComponent* GetBossResolutionComponent() const;
	UNF_BossContributionRewardComponent* GetBossContributionRewardComponent() const;
	UNF_EscapeKeyComponent* GetEscapeKeyComponent() const;
private:
	UPROPERTY(VisibleAnywhere, Category = "NF|Match|Build")
	TObjectPtr<UNF_BuildReadyComponent> BuildReadyComponent;

	UPROPERTY(VisibleAnywhere, Category = "NF|Match|Departure")
	TObjectPtr<UNF_MatchDepartureComponent> MatchDepartureComponent;

	UPROPERTY(VisibleAnywhere, Category = "NF|Match|Departure")
	TObjectPtr<UNF_BossEncounterComponent> BossEncounterComponent;

	UPROPERTY(VisibleAnywhere, Category = "NF|Match|Boss")
	TObjectPtr<UNF_BossResolutionComponent> BossResolutionComponent;

	UPROPERTY(VisibleAnywhere, Category = "NF|Match|Boss")
	TObjectPtr<UNF_BossContributionRewardComponent> BossContributionRewardComponent;

	UPROPERTY(VisibleAnywhere, Category = "NF|Match|Escape")
	TObjectPtr<UNF_EscapeKeyComponent> EscapeKeyComponent;

	UPROPERTY(VisibleAnywhere, Category = "NF|Match|Escape")
	TObjectPtr<UNF_EscapeComponent> EscapeComponent;

	UPROPERTY(VisibleAnywhere, Category = "NF|Match|Respawn")
	TObjectPtr<UNF_PlayerRespawnComponent> PlayerRespawnComponent;
	
	UPROPERTY(VisibleAnywhere, Category = "NF|Core")
	TObjectPtr<UNF_MatchResultComponent> MatchResultComponent;
#pragma endregion
	
#pragma region MatchCommon
public:
	// LifeComponent가 Pawn 부재 이유를 서버에서 조회할 때 사용한다.
	ENF_PlayerPawnState GetPlayerPawnState(const ANF_PlayerState* PlayerState) const;
	
	FNF_RequestMatchAbort RequestMatchAbort;
	FNF_OnMatchPlayerLeaving OnMatchPlayerLeaving;
	FNF_OnMatchCleanup OnMatchCleanup;
	
protected:
	// 테스트 게임모드 등에서 온라인 매치 연동 여부를 선택한다.
	virtual bool ShouldUseDedicatedMatchSubsystem() const;
	void NFAbortMatch(const FString& Reason, ENF_MatchEndReason EndReason = ENF_MatchEndReason::RuntimeFailure);
	
private:
	ANF_GameState* GetNFGameState() const;
	bool CanRespawnPlayer(const ANF_PlayerState* PlayerState) const;
	bool CollectMatchParticipants(TArray<ANF_PlayerState*>& OutParticipants) const;
	
	void AbortMatchDueToDepartures();
	void NotifyMatchCleanup();
	
	int32 CurrentPlayerCount = 0;
	bool bMatchAborting = false;
	bool bMatchCleanupNotified = false;
	FTimerHandle PhaseTimerHandle;
#pragma endregion
	
#pragma region WaitingPhase
public:
	// 서버에서 팀 배정과 PlayerState 반영을 완료한 뒤 호출
	void NotifyTeamsReady();

protected:
	bool AreTeamsReady() const { return bTeamsReady; }
	// 팀 배정 이후의 생존 상태 초기화와 매치 시작 처리를 공통으로 사용
	void HandleServerTeamIdsAssigned(const TArray<FNFServerTeamIdAssignment>& Assignments);
	
	UPROPERTY(EditDefaultsOnly, Category = "NF|Match")
	int32 InitialRequiredPlayers = 8;

private:
	void StartWaiting();
	void HandleWaitingPhaseExpired();	
	void TryCompleteInitialTeamSpawns();
	
	UPROPERTY(EditDefaultsOnly,Category = "NF|Match|Waiting",meta = (ClampMin = "1.0"))
	float WaitingDuration = 90.0f;

	bool bWaitingStarted = false;
	bool bTeamsReady = false;
	bool bInitialTeamSpawnsStarted = false;
	TArray<TWeakObjectPtr<ANF_PlayerState>> PendingInitialSpawnPlayers;
	FTimerHandle InitialSpawnReadyTimerHandle;
#pragma endregion
	
#pragma region BuildPhase
public:
	// BuildSystem이 서버에서 기본 빌드 적용 함수를 등록
	bool RegisterFallbackBuildHandler(const FNF_ApplyFallbackBuild& Handler);
	void UnregisterFallbackBuildHandler(const UObject* HandlerOwner);
	
private:
	void TryStartBuild();
	void EnterBuild();
	void HandleBuildPhaseExpired();
	void HandleBuildResolveSucceeded();
	void HandleBuildResolveFailed(const FString& Reason);
	
	UPROPERTY(EditDefaultsOnly, Category = "NF|Match")
	float BuildDuration = 60.0f;
#pragma endregion

#pragma region FarmingPhase
private:
	void EnterFarming();
	void HandleFarmingPhaseExpired();
	void HandleFarmingAssetsLoaded(const FString& Error);
	void TryEnterFarming();
	bool TrySpawnFieldShops(FString& OutError);
	
	UPROPERTY(EditDefaultsOnly, Category = "NF|Match")
	float FarmingDuration = 900.0f;
	UPROPERTY(Transient)
	TArray<TObjectPtr<ANF_BuildShopZone>> SpawnedFieldShops;
	
	bool bBuildResolvedForFarming = false;
	bool bFarmingAssetsReady = false;
	bool bFarmingTimeExpired = false;
#pragma endregion

#pragma region BossPhase
public:
	bool RegisterBossSpawnHandler(const FNF_RequestBossSpawn& Handler);
	void UnregisterBossSpawnHandler(const UObject* HandlerOwner);
	// 보스 시스템이 보스 처치 결과를 Core에 전달
	bool NotifyBossDefeated(const FNF_BossDefeatResult& DefeatResult);
	
private:
	void EnterBoss();
	void HandleBossAssetsLoaded(const FString& Error);
	void TryRequestBossSpawn();
	void HandleBossSpawnSucceeded(ANF_BossBase* Boss);
	void HandleBossSpawnFailed(const FString& Reason);
	void HandleBossDefeatResolved(const FNF_BossDefeatResult& DefeatResult);
	
	bool bBossAssetsReady = false;
#pragma endregion

#pragma region EscapePhase

public:
	bool RequestEscape(ANF_EscapeZone* Zone, ANF_PlayerState* Requester);
	void NotifyEscapeRangeExited(ANF_EscapeZone* Zone, ANF_PlayerState* PlayerState);
	// 탈출 시스템이 서버에서 터치다운 조건을 검증한 뒤 호출
	void NotifyEscapeSucceeded(int32 WinningTeamId);
	
protected:
	// PIE 테스트 게임모드 전용 진입점. 실제 상태 변경은 서버 Core에서만 처리한다.
	bool TryStartEscapeTest(ANF_PlayerState* Requester, FString& OutMessage);
	
private:
	void EnterEscape();
	FNF_EscapeValidationResult EvaluateEscapeRequest(ANF_EscapeZone* Zone, ANF_PlayerState* Requester);
	bool CanPlayerUseEscape(const ANF_PlayerState* PlayerState) const;
	
	void HandleInitialKeyAssignmentFailed(const FString& Reason);
	void HandleKeyOperationFailed(const FString& Reason);
	void HandleKeyStateChanged(const FNF_KeyPublicState& NewState);
	void SyncKeyMinimapForPlayer(ANF_PlayerController* PlayerController);

	// 이번 매치에서 서버가 생성한 탈출문.
	UPROPERTY(Transient)
	TObjectPtr<ANF_EscapeZone> SpawnedEscapeZone;
	
	FGuid KeyRevealSourceId;
#pragma endregion

#pragma region ResultPhase
public:
	FNF_RequestMatchCompleted RequestMatchCompleted;
	
	private:
	bool FinishMatch(const FNF_MatchResult& Result);
	void DispatchMatchConclusion();
	
	UPROPERTY(EditDefaultsOnly,Category = "NF|Match|Result",meta = (ClampMin = "0.1"))
	float ResultDisplayDuration = 15.0f;
	
	bool bMatchFinalized = false;
	bool bConclusionDispatched = false;
	FTimerHandle ResultDisplayTimerHandle;
#pragma endregion
};

