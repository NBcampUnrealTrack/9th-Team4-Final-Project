#include "UI/ViewModel/Status/NF_DeathStatusViewModel.h"

#include "Core/Gamemodes/NF_GameState.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

void UNF_DeathStatusViewModel::OnInitializeViewModel()
{
	Super::OnInitializeViewModel();
	StartRefreshTimer();
	RefreshViewModel();
}

void UNF_DeathStatusViewModel::OnViewModelContextChanged()
{
	Super::OnViewModelContextChanged();
	StopRefreshTimer();
	StartRefreshTimer();
	RefreshViewModel();
}

void UNF_DeathStatusViewModel::OnDeinitializeViewModel()
{
	StopRefreshTimer();
	ApplyDisplay(false, FText::GetEmpty());
	Super::OnDeinitializeViewModel();
}

ESlateVisibility UNF_DeathStatusViewModel::GetDeathPanelVisibility() const
{
	if (bShowDeathPanel)
	{
		return ESlateVisibility::HitTestInvisible;
	}

	return ESlateVisibility::Collapsed;
}

void UNF_DeathStatusViewModel::StartRefreshTimer()
{
	ULocalPlayer* LocalPlayer = GetViewModelContext().LocalPlayer.Get();
	if (!IsValid(LocalPlayer))return;

	UWorld* World = LocalPlayer->GetWorld();
	if (!IsValid(World))return;

	RefreshTimerWorld = World;
	World->GetTimerManager().SetTimer(
		RefreshTimerHandle,
		this,
		&ThisClass::RefreshViewModel,
		0.1f,
		true);
}

void UNF_DeathStatusViewModel::StopRefreshTimer()
{
	UWorld* World = RefreshTimerWorld.Get();
	if (IsValid(World))
	{
		World->GetTimerManager().ClearTimer(RefreshTimerHandle);
	}

	RefreshTimerHandle.Invalidate();
	RefreshTimerWorld.Reset();
}

void UNF_DeathStatusViewModel::RefreshViewModel()
{
	ULocalPlayer* LocalPlayer = GetViewModelContext().LocalPlayer.Get();
	APlayerState* LocalPlayerState = GetViewModelContext().PlayerState.Get();
	if (!IsValid(LocalPlayer) || !IsValid(LocalPlayerState))
	{
		ApplyDisplay(false, FText::GetEmpty());
		return;
	}

	UWorld* World = LocalPlayer->GetWorld();
	if (!IsValid(World))
	{
		ApplyDisplay(false, FText::GetEmpty());
		return;
	}

	ANF_GameState* NFGameState = World->GetGameState<ANF_GameState>();
	if (!IsValid(NFGameState))
	{
		ApplyDisplay(false, FText::GetEmpty());
		return;
	}

	// 경기 종료 후에는 결과 화면을 사용한다.
	if (NFGameState->GetMatchPhase() == ENF_MatchPhase::Finished)
	{
		ApplyDisplay(false, FText::GetEmpty());
		return;
	}

	FNF_PlayerRespawnState RespawnState;
	if (!NFGameState->GetPlayerRespawnState(LocalPlayerState, RespawnState))
	{
		ApplyDisplay(false, FText::GetEmpty());
		return;
	}

	switch (RespawnState.PawnState)
	{
	case ENF_PlayerPawnState::RespawnPending:
	{
		const double RemainingTime = FMath::Max(
			0.0,
			RespawnState.RespawnEndServerTime - NFGameState->GetServerWorldTimeSeconds());
		const int32 RemainingSeconds = FMath::CeilToInt(RemainingTime);

		// RichTextBlock 마크업. 남은 시간은 <Highlight> 스타일로 강조한다 (DT_NF_DeathDetailStyle).
		FText NewDetailText;
		if (RemainingSeconds > 0)
		{
			NewDetailText = FText::Format(
				NSLOCTEXT("NFDeathHUD", "RespawnCountdown", "부활까지 <Highlight>{0}초</>"),
				FText::AsNumber(RemainingSeconds));
		}
		else
		{
			// 서버의 Active 상태가 도착하기 전에는 패널을 유지한다.
			NewDetailText = NSLOCTEXT("NFDeathHUD", "Respawning", "부활 중입니다.");
		}

		ApplyDisplay(true, NewDetailText);
		break;
	}
	case ENF_PlayerPawnState::Eliminated:
		ApplyDisplay(
			true,
			NSLOCTEXT("NFDeathHUD", "RespawnUnavailable", "현재 페이즈에서는 부활할 수 없습니다."));
		break;

	case ENF_PlayerPawnState::Unknown:
	case ENF_PlayerPawnState::InitialSpawnPending:
	case ENF_PlayerPawnState::Active:
	default:
		ApplyDisplay(false, FText::GetEmpty());
		break;
	}
}

void UNF_DeathStatusViewModel::ApplyDisplay(
	bool bNewShowDeathPanel,
	const FText& NewDetailText)
{
	UE_MVVM_SET_PROPERTY_VALUE(DeathDetailText, NewDetailText);
	if (UE_MVVM_SET_PROPERTY_VALUE(bShowDeathPanel, bNewShowDeathPanel))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetDeathPanelVisibility);
	}
}
