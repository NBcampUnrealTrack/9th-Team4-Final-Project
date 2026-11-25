#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "NF_BuildShopTabButtonWidget.generated.h"

// @Owner: 황준현 | 2026-11-19. 빌드 상점 카테고리 탭(무기/장비/스킬) 버튼. 눌리면 자기 탭 번호를 알린다.
UCLASS()
class PROJECT_NF_API UNF_BuildShopTabButtonWidget : public UButton
{
	GENERATED_BODY()

public:
	DECLARE_DELEGATE_OneParam(FOnTabSelected, int32 /*TabIndex*/);

	void Setup(int32 InTabIndex, FOnTabSelected InOnTabSelected);

private:
	UFUNCTION()
	void HandleClicked();

	int32 TabIndex = INDEX_NONE;
	FOnTabSelected OnTabSelected;
};
