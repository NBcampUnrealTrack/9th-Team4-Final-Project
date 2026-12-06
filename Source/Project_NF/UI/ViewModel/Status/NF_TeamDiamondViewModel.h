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

	// 플레이어가 없는 표식(거점 등)에 팀 ID로 직접 색을 지정한다.
	UFUNCTION(BlueprintCallable, Category = "Team Diamond")
	void SetTeamId(int32 InTeamId);

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Team Diamond")
	FLinearColor DiamondColor = FLinearColor::Transparent;

private:
	void RefreshColor();

	TWeakObjectPtr<ANF_PlayerState> TargetPlayerState;

	UPROPERTY(Transient)
	TObjectPtr<UNF_PlayerCosmeticDataAsset> ColorDataAsset;
};