// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "Common/Data/Enum/NF_MatchPhase.h"
#include "Common/Data/Struct/NF_EscapeState.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_GameFlowViewModel.generated.h"

struct FNF_MatchState;
class ANF_GameState;
class UNF_NotificationDataAsset;
enum class ENF_NotificationType : uint8;

USTRUCT()
struct FNF_QueuedNotification
{
	GENERATED_BODY()

	FText Message;
	float DisplayDuration = 3.0f;
};

UCLASS()
class PROJECT_NF_API UNF_GameFlowViewModel : public UNF_ViewModelBase
{
	GENERATED_BODY()
	
public:
	UFUNCTION(BlueprintCallable, Category = "GameFlow|Notification")
	void EnqueueNotification(const FText& Message,float DisplayDuration = 3.0f);

	// HUD가 생성 직후 지정한다. 알림 종류별 문구와 표시 시간을 여기서 찾는다.
	void SetNotificationData(UNF_NotificationDataAsset* InNotificationData);

	// DataAsset에서 문구를 찾아 큐에 넣는다. 항목이 없으면 경고만 남긴다.
	void EnqueueNotificationByType(ENF_NotificationType Type);

	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|Phase")
	FText GetPhaseText() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|Phase")
	FText GetRemainingTimeText() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|Phase")
	ESlateVisibility GetPhaseTimerVisibility() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|Notification")
	ESlateVisibility GetNotificationVisibility() const;

	// 중앙 페이즈 알림이 재생되는 동안 MatchStatus를 숨긴다.
	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|PhaseNotification")
	ESlateVisibility GetMatchStatusVisibility() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|Escape")
	FText GetEscapeStatusText() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|Escape")
	FText GetEscapeRemainingTimeText() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|Escape")
	FText GetEscapeTotalTimeText() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|Escape")
	float GetEscapeProgressPercent() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|Escape")
	ESlateVisibility GetEscapeProgressVisibility() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|Escape")
	ESlateVisibility GetEscapeDetailsVisibility() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|Escape")
	ESlateVisibility GetEscapePausedVisibility() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|Conclusion")
	FText GetConclusionRemainingTimeText() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "GameFlow|Conclusion")
	ESlateVisibility GetConclusionTimerVisibility() const;

protected:
	virtual void OnInitializeViewModel() override;
	virtual void OnViewModelContextChanged() override;
	virtual void OnDeinitializeViewModel() override;

private:
	void TryBindGameState();
	void UnbindGameState();

	void StartRefreshTimer();
	void StopRefreshTimer();
	void RefreshViewModel();

	void RefreshFromGameState();
	void RefreshRemainingTime();
	void RefreshEscapeState();
	void RefreshEscapeRemainingTime();
	void RefreshConclusionTime();

	void ShowPhaseNotification(ENF_MatchPhase NewPhase);
	void UpdatePhaseNotification();
	void ClearPhaseNotification();
	void ShowNotification(const FNF_QueuedNotification& Notification);
	void UpdateNotification();
	void ShowNextNotification();
	void ClearNotification();

	void HandleMatchStateChanged(FNF_MatchState& NewMatchState);
	void HandleEscapeProgressChanged(const FNF_EscapeProgress& NewProgress);
	void HandleKeyAcquiredAnnouncementReceived(int32 AcquiredTeamId);
	void HandleNotificationReceived(ENF_NotificationType Type);

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|Phase",meta = (AllowPrivateAccess = "true"))
	ENF_MatchPhase CurrentPhase = ENF_MatchPhase::Waiting;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|Phase",meta = (AllowPrivateAccess = "true"))
	bool bShowPhaseTimer = false;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|Phase",meta = (AllowPrivateAccess = "true"))
	int32 RemainingPhaseSeconds = 0;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|Notification",meta = (AllowPrivateAccess = "true"))
	FText NotificationText;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|Notification",meta = (AllowPrivateAccess = "true"))
	bool bShowNotification = false;

	// 중앙 페이즈 알림 전용 문구. NotificationText는 일반 알림에만 사용한다.
	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|PhaseNotification",meta = (AllowPrivateAccess = "true"))
	FText PhaseNotificationText;

	// 값이 바뀔 때마다 WBP_NF_PhaseNotify가 페이드 연출을 재생한다.
	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|PhaseNotification",meta = (AllowPrivateAccess = "true"))
	int32 PhaseNotificationRequestId = 0;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|PhaseNotification",meta = (AllowPrivateAccess = "true"))
	bool bPhaseNotificationPlaying = false;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|Escape",meta = (AllowPrivateAccess = "true"))
	bool bShowEscapeProgress = false;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|Escape",meta = (AllowPrivateAccess = "true"))
	bool bEscapePaused = false;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|Escape",meta = (AllowPrivateAccess = "true"))
	ENF_EscapeState EscapeState = ENF_EscapeState::Idle;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|Escape",meta = (AllowPrivateAccess = "true"))
	float EscapeRemainingSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|Escape",meta = (AllowPrivateAccess = "true"))
	float EscapeTotalSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|Escape",meta = (AllowPrivateAccess = "true"))
	float EscapeProgressPercent = 0.0f;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|Conclusion",meta = (AllowPrivateAccess = "true"))
	bool bShowConclusionTimer = false;

	UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "GameFlow|Conclusion",meta = (AllowPrivateAccess = "true"))
	int32 RemainingConclusionSeconds = 0;

	UPROPERTY(Transient)
	TObjectPtr<ANF_GameState> GameState;

	UPROPERTY(Transient)
	TObjectPtr<UNF_NotificationDataAsset> NotificationData;

	TArray<FNF_QueuedNotification> PendingNotifications;

	TWeakObjectPtr<UWorld> RefreshTimerWorld;
	
	FTimerHandle RefreshTimerHandle;

	double NotificationEndWorldTime = 0.0;

	// PhaseFadeOut 애니메이션 길이와 맞춘다.

	double PhaseNotificationEndWorldTime = 0.0;
};
