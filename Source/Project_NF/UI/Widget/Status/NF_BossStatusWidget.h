#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_BossStatusWidget.generated.h"

// 보스 이름과 체력을 표시하는 WBP의 부모. MVVM 연결은 HUD가 담당한다.
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_BossStatusWidget : public UUserWidget
{
	GENERATED_BODY()
};
