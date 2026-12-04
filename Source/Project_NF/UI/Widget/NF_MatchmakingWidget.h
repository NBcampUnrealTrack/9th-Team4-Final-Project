// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_MatchmakingWidget.generated.h"

class UButton;
class UTextBlock;
class UNF_MatchmakingViewModel;
class UNF_ViewModelSubsystem;

/**
 * 매칭 대기열 참가/취소 화면.
 * WBP_Matchmaking(이 클래스를 부모로 한 WBP)이 있으면 그 디자인을 쓰고, 아래 BindWidgetOptional 이름으로 위젯을 찾는다.
 * WBP 없이 이 클래스를 직접 만들면 BuildWidgetTree()로 기본 화면을 코드에서 만든다.
 */
UCLASS()
class PROJECT_NF_API UNF_MatchmakingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Project Settings > Game > NF Match의 MatchmakingWidgetClass. 비어 있거나 못 찾으면 이 C++ 클래스. */
	static TSubclassOf<UNF_MatchmakingWidget> ResolveWidgetClass();

	/** 화면을 띄우자마자 매칭을 시작한다. ViewModel이 아직 없으면 NativeConstruct 끝에서 시작한다. */
	void RequestStartMatchmaking();

	/** "매칭 시작" / "매칭 취소" 버튼을 눌렀을 때. 로비 배경음 전환 등 화면 밖 연출용. */
	FSimpleMulticastDelegate OnStartRequested;
	FSimpleMulticastDelegate OnCancelRequested;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void BuildWidgetTree();
	void RefreshDisplay();
	void DisconnectViewModel();
	void RefreshSteamStatus();
	void LogSteamStartupDiagnostics(const FString& DefaultSubsystemName);
	void SetSteamStatus(const FString& StatusText, const FLinearColor& Color, bool bIsError);

	UFUNCTION()
	void HandleStartButtonClicked();

	UFUNCTION()
	void HandleCancelButtonClicked();

	UFUNCTION()
	void HandleSettingsButtonClicked();

	/** 매칭 중에도 커스터마이징 화면을 연다. 닫히면 이 화면으로 돌아온다. */
	UFUNCTION()
	void HandleCustomizeButtonClicked();

	/** 상단 바의 "커스터마이징" 탭. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> CustomizeButton;

	bool bStartWhenReady = false;

	/** 상단 바의 "설정" 탭. 매칭 로비 컨트롤러의 옵션창을 연다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> SettingsButton;

	/** 숫자만 보여 주는 칸("0 / 8", "00:00"). 제목은 WBP에 고정 글자로 둔다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PlayerCountValueText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ElapsedTimeValueText;

	/** "매칭 대기" 제목·인원·경과 시간 묶음. 대기열에 들어가 있는 동안에만 보인다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> MatchStatusPanel;

	/** WBP에서는 같은 이름의 위젯을 배치하면 자동으로 연결된다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> StartButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> CancelButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StateText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SteamStatusText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PlayerCountText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ElapsedTimeText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> FeedbackText;

	/** 현재 매칭 모드("· 2 vs 2"). "매칭 대기" 제목 옆에 둔다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> QueueModeText;

	UPROPERTY(Transient)
	TObjectPtr<UNF_MatchmakingViewModel> MatchmakingViewModel;

	TWeakObjectPtr<UNF_ViewModelSubsystem> ViewModelSubsystem;
	FString LastLoggedSteamStatus;
	bool bLoggedSteamStartupDiagnostics = false;
};
