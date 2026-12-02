#pragma once

#include "CoreMinimal.h"
#include "Components/WidgetComponent.h"
#include "TimerManager.h"
#include "NF_TeamSignWidgetComponent.generated.h"

class APawn;
class ANF_PlayerState;
class UNF_TeamSignDataAsset;
class UNF_TeamDiamondViewModel;
class UNF_TeamSignWidget;

UCLASS(ClassGroup = (UI), meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_TeamSignWidgetComponent : public UWidgetComponent
{
	GENERATED_BODY()

public:
	UNF_TeamSignWidgetComponent();

	const UNF_TeamSignDataAsset* GetTeamSignDataAsset() const{return TeamSignDataAsset.Get();}

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual void OnRegister() override;
private:
	void RefreshPresentation();
	void ApplyDataAssetSettings();
	bool ShouldShowTeamSign(const APawn* TargetPawn,const ANF_PlayerState* TargetState) const;
	
	UPROPERTY(EditAnywhere, Category = "Team Sign")
	TObjectPtr<UNF_TeamSignDataAsset> TeamSignDataAsset;
	
	UPROPERTY(Transient)
	TObjectPtr<UNF_TeamDiamondViewModel> ViewModel;

	UPROPERTY(EditDefaultsOnly, Category = "Team Sign")
	float NormalVisibleDistance = 2500.0f;
	
	TWeakObjectPtr<UNF_TeamSignWidget> BoundWidget;
	FTimerHandle RefreshTimerHandle;
	

};