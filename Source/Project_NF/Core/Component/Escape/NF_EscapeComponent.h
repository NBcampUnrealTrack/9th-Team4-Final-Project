#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Common/Data/Struct/NF_EscapeState.h"
#include "NF_EscapeComponent.generated.h"

class UNF_GameModeDataAsset;
class ANF_EscapeZone;
class ANF_PlayerState;
class APawn;
class UAbilitySystemComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FNF_OnEscapeSucceeded, int32);

UCLASS(ClassGroup = (NF))
class PROJECT_NF_API UNF_EscapeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_EscapeComponent();

	bool TrySpawnEscapeZone(const UNF_GameModeDataAsset* Settings, FString& OutError);
	void DestroyEscapeZone();
	bool TryStartEscape(ANF_EscapeZone* Zone, ANF_PlayerState* Requester);
	void CancelEscape();
	void HandlePlayerLeaving(ANF_PlayerState* PlayerState, APawn* LastPawn);
	void HandleRangeExited(ANF_EscapeZone* Zone, ANF_PlayerState* PlayerState);

	FNF_OnEscapeSucceeded OnEscapeSucceeded;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	FNF_EscapeValidationResult EvaluateEscapeRequest(ANF_EscapeZone* Zone, ANF_PlayerState* Requester) const;
	// 열쇠 미소지자가 문에 상호작용하면 그 플레이어에게만 안내 알림을 보낸다. 보냈거나 쿨다운 중이면 true.
	bool NotifyRequesterWithoutKey(ANF_PlayerState* Requester);
	bool CanHolderContinueEscape(ANF_PlayerState& Holder, ANF_EscapeZone& Zone) const;
	FNF_EscapeValidationResult EvaluateTeammateEscapeState(ANF_PlayerState& Holder, ANF_PlayerState& Teammate, ANF_EscapeZone& Zone) const;
	bool HasServerAuthority() const;
	double GetServerTime() const;
	void EvaluateActiveEscape();
	void MonitorEscape();
	void CompleteEscape();
	void StartCountdown(ENF_EscapeState NewState, float Duration);
	void PauseForTeammate();
	void ResumeWithTeammate();
	void ResetToTeamWaiting();
	void SwitchToSoloCountdown();
	void PublishProgress();
	void BindTeammateDeathEvent();
	void UnbindTeammateDeathEvent();
	void HandleTeammateDeathTagChanged(const FGameplayTag Tag, int32 NewCount);

	// 이번 매치에서 서버가 생성한 탈출문.
	UPROPERTY(Transient)
	TObjectPtr<ANF_EscapeZone> SpawnedEscapeZone;

	TWeakObjectPtr<ANF_EscapeZone> ActiveZone;
	TWeakObjectPtr<ANF_PlayerState> ActiveRequester;
	TWeakObjectPtr<ANF_PlayerState> StartingHolder;
	TWeakObjectPtr<ANF_PlayerState> ActiveTeammate;
	TWeakObjectPtr<UAbilitySystemComponent> TeammateASC;
	FDelegateHandle TeammateDeathTagHandle;

	ENF_EscapeState EscapeState = ENF_EscapeState::Idle;
	int32 EscapingTeamId = INDEX_NONE;
	double EndServerTime = 0.0;
	float TotalDuration = 0.0f;
	float RemainingTime = 0.0f;
	bool bEscaping = false;

	// 상호작용 연타로 알림 큐가 쌓이지 않도록 플레이어별 마지막 안내 시각(서버 월드 시간)을 기록한다.
	static constexpr double KeyRequiredNoticeCooldownSeconds = 3.0;
	TMap<TWeakObjectPtr<ANF_PlayerState>, double> LastKeyRequiredNoticeTimes;

	FTimerHandle MonitorTimerHandle;
	FTimerHandle CompletionTimerHandle;
};
