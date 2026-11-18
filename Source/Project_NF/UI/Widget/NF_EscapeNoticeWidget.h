#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_EscapeNoticeWidget.generated.h"

// 화면 중앙 상단 탈출 안내 및 일반 알림
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_EscapeNoticeWidget : public UUserWidget
{
	GENERATED_BODY()
};