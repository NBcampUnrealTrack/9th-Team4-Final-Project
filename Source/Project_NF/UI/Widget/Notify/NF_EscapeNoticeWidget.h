#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_EscapeNoticeWidget.generated.h"

// 화면 중앙 상단 탈출 진행 게이지. 일반 알림은 NF_NotificationWidget이 담당한다.
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_EscapeNoticeWidget : public UUserWidget
{
	GENERATED_BODY()
};