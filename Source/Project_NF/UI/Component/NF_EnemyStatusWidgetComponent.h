#pragma once

#include "CoreMinimal.h"
#include "Components/WidgetComponent.h"
#include "NF_EnemyStatusWidgetComponent.generated.h"

class APlayerController;
class UNF_EnemyStatusDisplayDataAsset;
class UNF_EnemyStatusViewModel;
class UNF_EnemyStatusWidget;

// 플레이어 BP에 부착
UCLASS(ClassGroup = (UI), meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_EnemyStatusWidgetComponent : public UWidgetComponent
{
	GENERATED_BODY()

public:
	UNF_EnemyStatusWidgetComponent();

	void ShowStatus(APlayerController* ViewingController, UNF_EnemyStatusViewModel* InViewModel);
	void HideStatus(APlayerController* ViewingController);

protected:
	virtual void OnRegister() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void ApplyDataAssetSettings();
	bool EnsureWidgetCreated(APlayerController* ViewingController);

	UPROPERTY(EditAnywhere, Category = "EnemyStatus")
	TObjectPtr<UNF_EnemyStatusDisplayDataAsset> DisplayDataAsset;

	UPROPERTY(Transient)
	TObjectPtr<UNF_EnemyStatusWidget> StatusWidget;

	TWeakObjectPtr<APlayerController> ViewingPlayer;
	TWeakObjectPtr<UNF_EnemyStatusViewModel> BoundViewModel;
};
