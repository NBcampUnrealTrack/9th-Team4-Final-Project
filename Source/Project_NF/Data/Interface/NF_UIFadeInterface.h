#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "NF_UIFadeInterface.generated.h"

UINTERFACE(BlueprintType)
class UNF_UIFadeInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * UIManager가 관리하는 위젯의 페이드 시간을 위젯별로 바꿀 때 구현한다.
 * 구현하지 않으면 UIManager 기본값(DefaultFadeInDuration / DefaultFadeOutDuration)을 쓴다.
 * 음수 = 기본값 사용, 0 = 페이드 없이 즉시 표시/제거.
 * WBP에서도 Class Settings > Interfaces에 추가해 오버라이드할 수 있다.
 */
class PROJECT_NF_API INF_UIFadeInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "NF|UI|Fade")
	float GetUIFadeInDuration() const;
	virtual float GetUIFadeInDuration_Implementation() const { return -1.0f; }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "NF|UI|Fade")
	float GetUIFadeOutDuration() const;
	virtual float GetUIFadeOutDuration_Implementation() const { return -1.0f; }
};
