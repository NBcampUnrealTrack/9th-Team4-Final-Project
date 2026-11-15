#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_EnemyStatusWidget.generated.h"

class UNF_EnemyStatusViewModel;

UCLASS(Abstract)
class PROJECT_NF_API UNF_EnemyStatusWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// WBP에서 Manual 방식의 EnemyStatus ViewModel에 연결한다.
	UFUNCTION(BlueprintImplementableEvent, Category = "EnemyStatus")
	void AssignViewModel(UNF_EnemyStatusViewModel* InViewModel);
};
