// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Common/Data/Struct/NF_MatchResult.h"
#include "GameFramework/PlayerController.h"
#include "Core/Match/NF_MatchRules.h"
#include "NF_MatchLobbyPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;
class UNF_MatchmakingWidget;

/** Player controller behavior used by the matchmaking lobby and local player UI. */
UCLASS()
class PROJECT_NF_API ANF_MatchLobbyPlayerController : public APlayerController
{
	GENERATED_BODY()

protected:
	UPROPERTY(EditAnywhere, Category = "Input|Input Mappings")
	TArray<TObjectPtr<UInputMappingContext>> DefaultMappingContexts;

	UPROPERTY(EditAnywhere, Category = "Input|Input Mappings")
	TArray<TObjectPtr<UInputMappingContext>> MobileExcludedMappingContexts;

	UPROPERTY(EditAnywhere, Category = "Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	UPROPERTY()
	TObjectPtr<UNF_MatchmakingWidget> MatchmakingWidget;

	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	virtual void BeginPlay() override;
	virtual void PostNetInit() override;
	virtual void SetupInputComponent() override;
	bool ShouldUseTouchControls() const;

public:
	/** Screen selection belongs to the caller, not the generic UI manager. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|UI")
	TSubclassOf<UUserWidget> OptionsWidgetClass;

	/** F10·설정 탭. 옵션창이 이미 떠 있으면 닫고(토글), 열 수 없는 때(로비 연출·로딩 중, 매칭 성사 후)에는 무시한다. */
	UFUNCTION(BlueprintCallable, Category = "NF|UI")
	void OpenOptions();

	/** 로비 화면(시작/매칭/커스터마이징)이 맨 위에 있고 매칭이 아직 잡히지 않았을 때만 true. */
	UFUNCTION(BlueprintPure, Category = "NF|UI")
	bool CanOpenOptions() const;

	/** 매칭 UI를 띄운다. 이미 떠 있으면 그것을 돌려준다. */
	UFUNCTION(BlueprintCallable, Category = "NF|UI")
	UNF_MatchmakingWidget* ShowMatchmakingScreen();
	UFUNCTION(Client, Reliable)
	void ClientHandleMatchCompleted(const FNF_MatchResult& Result);

	/** Submit the lobby's finalized roster after this controller reaches the allocated match server. */
	UFUNCTION(BlueprintCallable, Category = "Matchmaking|Server")
	bool SubmitPendingMatchTeamsToServer();

	UFUNCTION(Client, Reliable)
	void ClientHandleMatchAborted(const FString& Reason);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** 매칭이 잡히면(서버 준비·접속·진행) 열려 있는 옵션창을 닫는다. */
	UFUNCTION()
	void HandleMatchStateChanged(ENFMatchState NewState);

	/** 옵션창이 맨 위에 떠 있으면 닫는다. 닫았으면 true. */
	bool CloseOptionsIfOpen();

	UFUNCTION(Server, Reliable)
	void ServerSubmitMatchTeams(const FString& ClaimedPlayerId, const TArray<FNFMatchTeamAssignment>& Teams);
};
