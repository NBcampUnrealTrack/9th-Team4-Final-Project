#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_TeamSignWidget.generated.h"

class UNF_TeamDiamondViewModel;

UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_TeamSignWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Team Sign")
	void SetTeamDiamondViewModel(UNF_TeamDiamondViewModel* NewViewModel);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	
private:
	void ApplyViewModel(UNF_TeamDiamondViewModel* InViewModel);

	UPROPERTY(Transient)
	TObjectPtr<UNF_TeamDiamondViewModel> AssignedTeamViewModel;
};