#include "UI/ViewModel/GamePlay/NF_KillFeedViewModel.h"

#include "Core/Gamemodes/NF_GameState.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "UI/ViewModel/GamePlay/NF_KillFeedEntryViewModel.h"

TArray<UNF_KillFeedEntryViewModel*> UNF_KillFeedViewModel::GetEntries() const
{
	TArray<UNF_KillFeedEntryViewModel*> Result;
	Result.Reserve(Entries.Num());

	for (const TObjectPtr<UNF_KillFeedEntryViewModel>& Entry : Entries)
	{
		Result.Add(Entry.Get());
	}

	return Result;
}

void UNF_KillFeedViewModel::OnInitializeViewModel()
{
	Super::OnInitializeViewModel();
	StartRefreshTimer();
	Refresh();
}

void UNF_KillFeedViewModel::OnViewModelContextChanged()
{
	Super::OnViewModelContextChanged();

	StartRefreshTimer();
	Refresh();
}

void UNF_KillFeedViewModel::OnDeinitializeViewModel()
{
	StopRefreshTimer();
	UnbindGameState();
	ClearEntries();
	Super::OnDeinitializeViewModel();
}

void UNF_KillFeedViewModel::StartRefreshTimer()
{
	ULocalPlayer* LocalPlayer = GetViewModelContext().LocalPlayer.Get();
	if (!IsValid(LocalPlayer)) return;

	UWorld* World = LocalPlayer->GetWorld();
	if (!IsValid(World)) return;

	if (TimerWorld.Get() == World && World->GetTimerManager().IsTimerActive(RefreshTimerHandle)) return;

	StopRefreshTimer();
	UnbindGameState();
	ClearEntries();
	TimerWorld = World;

	World->GetTimerManager().SetTimer(RefreshTimerHandle, this, &ThisClass::Refresh, 0.1f, true);
}

void UNF_KillFeedViewModel::StopRefreshTimer()
{
	UWorld* World = TimerWorld.Get();
	if (IsValid(World))
	{
		World->GetTimerManager().ClearTimer(RefreshTimerHandle);
	}

	RefreshTimerHandle.Invalidate();
	TimerWorld.Reset();
}

void UNF_KillFeedViewModel::Refresh()
{
	TryBindGameState();

	UWorld* World = TimerWorld.Get();
	if (!IsValid(World)) return;

	const double Now = World->GetTimeSeconds();
	const int32 RemovedCount = Entries.RemoveAll([Now](const TObjectPtr<UNF_KillFeedEntryViewModel>& Entry)
		{
			if (!IsValid(Entry.Get())) {return true;}

			return Entry->GetExpireTime() <= Now;
		});

	if (RemovedCount > 0)
	{
		NotifyEntriesChanged();
	}
}

void UNF_KillFeedViewModel::TryBindGameState()
{
	UWorld* World = TimerWorld.Get();
	if (!IsValid(World)) return;

	ANF_GameState* CurrentGameState = World->GetGameState<ANF_GameState>();
	if (CurrentGameState == BoundGameState.Get()) return;

	UnbindGameState();
	ClearEntries();

	if (!IsValid(CurrentGameState)) return;

	BoundGameState = CurrentGameState;
	KillFeedDelegateHandle = CurrentGameState->OnKillFeedReceived.AddUObject(this, &ThisClass::HandleKillFeedReceived);
}

void UNF_KillFeedViewModel::UnbindGameState()
{
	ANF_GameState* GameState = BoundGameState.Get();
	if (IsValid(GameState))
	{
		GameState->OnKillFeedReceived.Remove(KillFeedDelegateHandle);
	}

	KillFeedDelegateHandle.Reset();
	BoundGameState.Reset();
}

void UNF_KillFeedViewModel::HandleKillFeedReceived(const FNF_KillFeedEntry& Entry)
{
	UWorld* World = TimerWorld.Get();
	if (!IsValid(World)) return;

	const ANF_GameState* GameState = BoundGameState.Get();
	if (!IsValid(GameState)) return;

	const float DisplayDuration = GameState->GetUINotificationDurations().KillFeed;
	UNF_KillFeedEntryViewModel* NewEntry = NewObject<UNF_KillFeedEntryViewModel>(this);
	NewEntry->InitializeEntry(Entry, World->GetTimeSeconds() + DisplayDuration, GetLocalPlayerId());

	// 최신 로그를 위에 배치한다.
	Entries.Insert(NewEntry, 0);
	if (Entries.Num() > MaxEntries)
	{
		Entries.SetNum(MaxEntries);
	}

	NotifyEntriesChanged();
}

int32 UNF_KillFeedViewModel::GetLocalPlayerId() const
{
	const FNF_ViewModelContext& Context = GetViewModelContext();

	const APlayerState* PlayerState = Context.PlayerState.Get();
	if (!IsValid(PlayerState))
	{
		if (const APlayerController* PlayerController = Context.PlayerController.Get())
		{
			PlayerState = PlayerController->PlayerState;
		}
	}

	return IsValid(PlayerState) ? PlayerState->GetPlayerId() : INDEX_NONE;
}

void UNF_KillFeedViewModel::ClearEntries()
{
	if (Entries.IsEmpty()) return;

	Entries.Reset();
	NotifyEntriesChanged();
}

void UNF_KillFeedViewModel::NotifyEntriesChanged()
{
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetEntries);
}
