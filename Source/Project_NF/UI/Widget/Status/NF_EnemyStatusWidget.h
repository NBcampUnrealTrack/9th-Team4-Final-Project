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
	// C++에서 WBP의 Manual EnemyStatus 슬롯에 직접 연결한다.
	void AssignViewModel(UNF_EnemyStatusViewModel* InViewModel);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void UpdateViewModelBinding(UNF_EnemyStatusViewModel* InViewModel);

	// Widget이 재구성되면 동일한 ViewModel을 다시 연결한다.
	UPROPERTY(Transient)
	TObjectPtr<UNF_EnemyStatusViewModel> ViewModel;
};
