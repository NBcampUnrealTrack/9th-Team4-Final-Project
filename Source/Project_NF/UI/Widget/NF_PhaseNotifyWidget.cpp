#include "NF_PhaseNotifyWidget.h"

#include "Animation/WidgetAnimation.h"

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

	PlayAnimation(PhaseFadeOut, 0.0f, 1, EUMGSequencePlayMode::Forward, 1.0f, true);
}
