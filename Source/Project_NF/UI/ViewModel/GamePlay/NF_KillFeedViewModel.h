#pragma once

#include "CoreMinimal.h"
#include "TimerManager.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_KillFeedViewModel.generated.h"

class ANF_GameState;
class UNF_KillFeedEntryViewModel;
struct FNF_KillFeedEntry;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_KillFeedViewModel : public UNF_ViewModelBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, FieldNotify, Category = "NF|UI|KillFeed")
	TArray<UNF_KillFeedEntryViewModel*> GetEntries() const;

protected:
	virtual void OnInitializeViewModel() override;
	virtual void OnViewModelContextChanged() override;
	virtual void OnDeinitializeViewModel() override;

private:
	void StartRefreshTimer();
	void StopRefreshTimer();
	void Refresh();
	void TryBindGameState();
	void UnbindGameState();
	void HandleKillFeedReceived(const FNF_KillFeedEntry& Entry);
	int32 GetLocalPlayerId() const;
	void ClearEntries();
	void NotifyEntriesChanged();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNF_KillFeedEntryViewModel>> Entries;

	TWeakObjectPtr<ANF_GameState> BoundGameState;
	TWeakObjectPtr<UWorld> TimerWorld;
	FDelegateHandle KillFeedDelegateHandle;
	FTimerHandle RefreshTimerHandle;

	static constexpr int32 MaxEntries = 5;
	static constexpr float DisplayDuration = 5.0f;
};
