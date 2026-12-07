#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_PhaseNotifyWidget.generated.h"

class UWidgetAnimation;

// 화면 중앙 페이즈 전환 알림
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_PhaseNotifyWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// WBP의 MVVM 바인딩(PhaseNotificationRequestId)으로 호출된다.
	UFUNCTION(BlueprintCallable, Category = "NF|UI|PhaseNotify")
	void PlayPhaseNotification(int32 RequestId);

protected:
	// WBP_NF_PhaseNotify의 페이드 아웃 애니메이션 (BD_PhaseNotification Render Opacity 1 -> 0, 3초)
	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> PhaseFadeOut;

private:
	int32 LastPlayedRequestId = 0;
};