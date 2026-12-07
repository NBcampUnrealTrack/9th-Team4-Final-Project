#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_NotificationWidget.generated.h"

// 화면 중앙 일반 알림(보스 처치 등). MVVM 연결은 HUD가 담당한다.
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_NotificationWidget : public UUserWidget
{
	GENERATED_BODY()
};
