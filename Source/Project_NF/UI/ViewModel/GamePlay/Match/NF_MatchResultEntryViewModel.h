#pragma once

#include "CoreMinimal.h"
#include "Data/Struct/NF_MatchPlayerResult.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_MatchResultEntryViewModel.generated.h"

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_MatchResultEntryViewModel : public UNF_ViewModelBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category = "NF|MatchResult")
	FNF_MatchPlayerResult Record;

	UPROPERTY(BlueprintReadOnly, Category = "NF|MatchResult")
	FText CombatRankText;

	UPROPERTY(BlueprintReadOnly, Category = "NF|MatchResult")
	FText BossRankText;

	UPROPERTY(BlueprintReadOnly, Category = "NF|MatchResult")
	FText BossDamageText;
};