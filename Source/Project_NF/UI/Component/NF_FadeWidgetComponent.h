#pragma once

#include "CoreMinimal.h"
#include "Components/WidgetComponent.h"
#include "NF_FadeWidgetComponent.generated.h"

/**
 * 표시/숨김 시 위젯을 페이드시키는 WidgetComponent.
 * SetVisibility 대신 SetVisibleWithFade를 호출하면 된다. 위젯 틱 없이 월드 타이머로 처리한다.
 * 체력바, 상호작용 팝업처럼 월드에 붙는 위젯이 사용한다. (UIManager 관리 위젯은 UIManager가 페이드한다.)
 */
UCLASS(ClassGroup = (UI), meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_FadeWidgetComponent : public UWidgetComponent
{
	GENERATED_BODY()

public:
	// 보이기: 투명에서 서서히 나타난다. 숨기기: 서서히 사라진 뒤 SetVisibility(false).
	// 같은 값으로 반복 호출해도 안전하다. 사라지는 중에 다시 보이면 현재 투명도에서 되돌아온다.
	UFUNCTION(BlueprintCallable, Category = "NF|UI|Fade")
	void SetVisibleWithFade(bool bNewVisible);

	// 페이드 없이 즉시 적용한다.
	UFUNCTION(BlueprintCallable, Category = "NF|UI|Fade")
	void SetVisibleImmediate(bool bNewVisible);

	// 페이드 표시 상태(사라지는 중이면 false).
	UFUNCTION(BlueprintPure, Category = "NF|UI|Fade")
	bool IsShownWithFade() const { return IsVisible() && TargetOpacity > 0.0f; }

	// UWidgetComponent로 들고 있는 곳에서 쓰는 헬퍼. 페이드 컴포넌트가 아니면 SetVisibility로 대신한다.
	static void SetComponentVisibleWithFade(UWidgetComponent* Component, bool bNewVisible);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 페이드아웃이 끝나 실제로 숨겨진 직후 호출된다.
	virtual void OnFadeOutFinished() {}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF|UI|Fade", meta = (ClampMin = "0.0", Units = "s"))
	float FadeInDuration = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF|UI|Fade", meta = (ClampMin = "0.0", Units = "s"))
	float FadeOutDuration = 0.15f;

private:
	void StartFadeTimer();
	void StopFadeTimer();
	void TickFade();
	void ApplyOpacity(float Opacity) const;
	void FinishHide();

	float CurrentOpacity = 1.0f;
	float TargetOpacity = 1.0f;
	FTimerHandle FadeTimer;
	double LastFadeTime = 0.0;
};
