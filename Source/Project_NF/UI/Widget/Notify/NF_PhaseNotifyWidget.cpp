#include "NF_PhaseNotifyWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Core/Gamemodes/NF_GameState.h"
#include "Engine/World.h"

void UNF_PhaseNotifyWidget::PlayPhaseNotification(const int32 RequestId)
{
	// 슬롯 연결 시 초기값(0)으로도 호출되므로 실제 요청만 재생한다.
	if (RequestId <= 0 || RequestId == LastPlayedRequestId)return;

	LastPlayedRequestId = RequestId;

	if (!IsValid(PhaseFadeOut))
	{
		UE_LOG(LogTemp, Warning, TEXT("[NF HUD] %s에 PhaseFadeOut 애니메이션이 없습니다."), *GetName());
		return;
	}

	const UWorld* World = GetWorld();
	if (!IsValid(World)) return;
	const ANF_GameState* GameState = World->GetGameState<ANF_GameState>();
	if (!IsValid(GameState)) return;

	const float AnimationLength = PhaseFadeOut->GetEndTime() - PhaseFadeOut->GetStartTime();
	if (AnimationLength <= 0.0f) return;
	const float PlaybackSpeed = AnimationLength / GameState->GetUINotificationDurations().PhaseNotification;
	PlayAnimation(PhaseFadeOut, 0.0f, 1, EUMGSequencePlayMode::Forward, PlaybackSpeed, true);
}
