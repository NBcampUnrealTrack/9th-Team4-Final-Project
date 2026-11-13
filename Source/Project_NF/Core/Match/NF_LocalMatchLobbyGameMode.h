#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "NF_LocalMatchLobbyGameMode.generated.h"

class UNF_MatchmakingWidget;

UCLASS()
class PROJECT_NF_API ANF_LocalMatchLobbyGameState : public AGameStateBase
{
	GENERATED_BODY()
public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void SetQueueCount(int32 Count);
	int32 GetQueueCount() const { return QueuedCount; }
	void SetMatchMapPackageName(const FString& PackageName);
	const FString& GetMatchMapPackageName() const { return MatchMapPackageName; }
private:
	UPROPERTY(ReplicatedUsing=OnRep_QueuedCount)
	int32 QueuedCount = 0;
	/** Resolved destination package, replicated so clients can recognize the match map after travel. */
	UPROPERTY(ReplicatedUsing=OnRep_QueuedCount)
	FString MatchMapPackageName;
	UFUNCTION()
	void OnRep_QueuedCount();
};

UCLASS()
class PROJECT_NF_API ANF_LocalMatchLobbyPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UFUNCTION(Server, Reliable)
	void ServerSetQueued(bool bInQueue);
	void SetQueuedOnServer(bool bInQueue);
	void SyncLocalQueue();
private:
	UPROPERTY(ReplicatedUsing=OnRep_Queued)
	bool bQueued = false;
	UFUNCTION()
	void OnRep_Queued();
	UPROPERTY(Transient)
	TObjectPtr<UNF_MatchmakingWidget> MatchWidget;
};

/**
 * IP-only playtest lobby. Connected players opt into the queue.
 * When the queue is full the server travels everyone to MatchMap (default: ReleaseLevel).
 * Create a Blueprint subclass to change MatchMap / MatchGameModeClass.
 */
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_LocalMatchLobbyGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ANF_LocalMatchLobbyGameMode();
	virtual void PreLogin(const FString& Options, const FString& Address,
		const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void InitGameState() override;
	void SetPlayerQueued(ANF_LocalMatchLobbyPlayerController* Player, bool bInQueue);

	/** Package name the server will travel to; falls back to DevLevel (with a warning) when MatchMap is empty or missing. */
	UFUNCTION(BlueprintPure, Category = "Match|Travel")
	FString ResolveMatchMapPackageName() const;

protected:
	/** Map loaded after matchmaking succeeds. Must also be listed in Project Settings > Packaging > List of maps to include. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match|Travel")
	TSoftObjectPtr<UWorld> MatchMap;

	/** GameMode forced on the match map via ?game=. Leave empty to use the map's own GameMode override. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match|Travel")
	TSoftClassPtr<AGameModeBase> MatchGameModeClass;

private:
	FString BuildTravelURL() const;
	void UpdateQueueCount();
	void StartMatchIfReady();
	TSet<TWeakObjectPtr<ANF_LocalMatchLobbyPlayerController>> QueuedPlayers;
	FTimerHandle StartTimer;
	bool bStarting = false;
};
