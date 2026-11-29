#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "NF_TeamDiamondViewModel.generated.h"

class ANF_PlayerState;
class UNF_PlayerCosmeticDataAsset;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_TeamDiamondViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void SetTargetPlayerState(ANF_PlayerState* NewPlayerState);

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Team Diamond")
	FLinearColor DiamondColor = FLinearColor::Transparent;

private:
	void RefreshColor();

	TWeakObjectPtr<ANF_PlayerState> TargetPlayerState;

	UPROPERTY(Transient)
	TObjectPtr<UNF_PlayerCosmeticDataAsset> ColorDataAsset;
};