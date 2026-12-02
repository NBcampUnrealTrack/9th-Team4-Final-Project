#pragma once

#include "CoreMinimal.h"
#include "Data/Struct/NF_MatchResult.h"
#include "Match/NF_MatchResultEntryViewModel.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_MatchResultViewModel.generated.h"

/** 서버에서 확정한 결과를 로컬 팀 기준의 표시 데이터로 변환한다. */
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_MatchResultViewModel : public UNF_ViewModelBase
{
	GENERATED_BODY()

public:
	// LocalPlayerId: 본인 행 하이라이트용. 모르면 INDEX_NONE.
	void ApplyResult(const FNF_MatchResult& Result, int32 LocalTeamId, int32 LocalPlayerId = INDEX_NONE);
	void SetReturnPending(bool bPending);

	UFUNCTION(BlueprintPure, Category = "NF|UI|MatchResult")
	FText GetResultText() const { return ResultText; }

	UFUNCTION(BlueprintPure, Category = "NF|UI|MatchResult")
	bool GetCanReturn() const { return bCanReturn; }

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|MatchResult")
	TArray<TObjectPtr<UNF_MatchResultEntryViewModel>> CombatEntries;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|MatchResult")
	TArray<TObjectPtr<UNF_MatchResultEntryViewModel>> BossEntries;
private:
	void RefreshCanReturn();
	void RebuildBoards(const TArray<FNF_MatchPlayerResult>& Records, int32 LocalPlayerId);
	
	// RichTextBlock 마크업. 팀 부분은 <Team>...</> 스타일로 감싼다.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|MatchResult", meta = (AllowPrivateAccess = "true"))
	FText ResultText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|MatchResult", meta = (AllowPrivateAccess = "true"))
	bool bCanReturn = false;

	bool bHasResult = false;
	bool bReturnPending = false;
};
