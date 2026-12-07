#pragma once

#include "CoreMinimal.h"
#include "Common/Data/Enum/NF_NotificationType.h"
#include "Common/Data/Struct/NF_MatchResult.h"
#include "GameFramework/PlayerController.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
#include "Player/Data/Enum/NF_PlayerActionType.h"
#include "GamePlay/Minimap/NF_MinimapRevealRegistry.h"
#include "NF_PlayerController.generated.h"


struct FNF_InputModeSettings;
class UNF_TeamSpectatorComponent;
class UNF_ScoreboardWidget;
class UNF_EnemyStatusWidgetComponent;
class UNF_EnemyStatusDisplayComponent;
class UNF_MatchResultPresenterComponent;
enum class ENF_PlayerActionType : uint8;
enum class ENF_PlayerInteractTypeEnum : uint8;
enum class ENF_BuildShopUIState : uint8;
struct FInputActionValue;
class UNF_PlayerControllerDataAsset;
class UMotionMatchingInputDataAsset;


UCLASS()
class PROJECT_NF_API ANF_PlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:
	ANF_PlayerController();
	

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnRep_PlayerState() override;
	
	virtual void AcknowledgePossession(class APawn* P) override;
	
	virtual void BeginPlay() override;
	
	virtual void SetupInputComponent() override;
	
	virtual void AddYawInput(float Val) override;
	virtual void AddPitchInput(float Val) override;
	
private:
	void ConfigDataAsset();
	void ConfigBindDelegate();
	float GetMouseSensitive();
	

	

#pragma region Input
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlayerController|MatchSystem")
	TObjectPtr<UNF_MatchResultPresenterComponent> NF_MatchResultPresenterComponent;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PlayerController|MotionMatching")
	TObjectPtr<UMotionMatchingInputDataAsset> MotionMatchingInputDataAsset;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PlayerController|Input")
	TObjectPtr<UNF_PlayerControllerDataAsset> NF_PlayerControllerDataAsset;
	
	
	ENF_PlayerActionType NF_PlayerActionType = ENF_PlayerActionType::None;
	
	
	bool bIsToggleZoom_PC = false;
	bool bIsSprintToggle_PC = false;
	bool bIsWalkToggle_PC = false;
	bool bIsCrouchToggle_PC = true;
	
	bool bIsZoomIn = false;
	
	
	float MouseSensitive = 1.0f;
	float SR_ZoomSensitive = 0.5f;
	
	void OnToggleZoomChanged(bool bNewIsToggleZoom);
	
	void InputConfig();
	
	void BindInputButton();
	
	
	
	void TryAction(ENF_PlayerActionType PlayerActionType);
	
	void IsBuildShopAction(ENF_PlayerActionType PlayerActionType);
	
	void IsCombatAction(ENF_PlayerActionType PlayerActionType);
	
	void ZoomSelector(ENF_PlayerActionType PlayerActionType);
	

	
private:
	void OpenOption(ENF_PlayerActionType PlayerActionType);
	
	void OnChangedToggleOption(APlayerController* PlayerController, const FNF_InputModeSettings& ToggleOption);
#pragma endregion 


#pragma region BuildShop
protected:
	UPROPERTY(Replicated)
	ENF_BuildShopUIState CurrentBuildShopType = ENF_BuildShopUIState::None;
	
	UFUNCTION(BlueprintCallable, Category = "PlayerController|UI")
	void ReleaseGameplayInputForUI();
	
	void OnInteractBuildShop(APlayerController* SendController, ENF_BuildShopUIState BuildShopType);
#pragma endregion
	
	
#pragma region UI
public:
	UPROPERTY(EditAnywhere, Category = "PlayerController|UI")
	TObjectPtr<UNF_EnemyStatusDisplayComponent> NF_EnemyStatusDisplayComponent;
	
	UPROPERTY(EditAnywhere, Category = "PlayerController|UI")
	TObjectPtr<UNF_EnemyStatusWidgetComponent > NF_EnemyStatusWidgetComponent;
	
	UFUNCTION(Client, Unreliable)
	void ClientRPC_NotifyTeamHit(APawn* TargetPawn, double HitServerTime);
	
	void NotifyWeaponHitConfirmed();
	void NotifyDamageReceived();
	
	void AuthorityNotifyTeamHit(APawn* TargetPawn);
	
	UFUNCTION(Client, Reliable)
	void ClientRPC_ShowNotification(ENF_NotificationType Type);

private:
	UPROPERTY(Transient)
	TObjectPtr<UNF_ScoreboardWidget> ScoreboardWidget;
	
	UFUNCTION(Client, Unreliable)
	void ClientRPC_NotifyWeaponHitConfirmed();
	
	UFUNCTION(Client, Reliable)
	void ClientRPC_NotifyDamageReceived();
	
	void CreateGameHUD();
	void RefreshViewModel();
	
	bool IsFromScoreboardButton(ENF_PlayerActionType PlayerActionType);
#pragma endregion 


#pragma region NotDevelopedByMe
public:
	UFUNCTION(Client, Reliable)
	void ClientHandleMatchCompleted(const FNF_MatchResult& Result);

	UFUNCTION(BlueprintCallable, Category = "PlayerController|Minimap|Reveal")
	UNF_MinimapRevealRegistry* GetMinimapRevealRegistry();
	
private:
	// Server keeps disclosure reasons; only the owning client receives the snapshot.
	UPROPERTY(Transient)
	TObjectPtr<UNF_MinimapRevealRegistry> MinimapRevealRegistry;
	FTimerHandle MinimapRevealTimer;
	bool bSentMinimapReveals = false;
	void UpdateMinimapReveals();
	UFUNCTION(Client, Reliable)
	void ClientReceiveMinimapReveals(const TArray<FNF_MinimapRevealMarker>& Markers);
	
	void RefreshMiniMap();
#pragma endregion 
	
	
#pragma region Spectator
public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Spectator", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNF_TeamSpectatorComponent> TeamSpectatorComponent;
	
private:
	void BindTeamSpectatorFunction();
#pragma endregion 
	

#pragma region MatchSystem
private:
	UFUNCTION(Server, Reliable)
	void ServerSubmitMatchTeams(const FString& ClaimedPlayerId, const TArray<FNFMatchTeamAssignment>& Teams);
	
	void SubmitPendingMatchTeams();
	
	void MatchingTimer();
	void ClearMatchingTimer();
	
	FTimerHandle MatchTeamSubmissionTimer;
#pragma endregion 
};
