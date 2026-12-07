#pragma once

#include "CoreMinimal.h"
#include "Common/Data/Struct/NF_MatchResult.h"
#include "NF_MatchResultEntryViewModel.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_MatchResultViewModel.generated.h"

class UNF_PlayerCosmeticDataAsset;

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
	bool GetCanReturn() const { return bCanReturn; }

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|MatchResult")
	TArray<TObjectPtr<UNF_MatchResultEntryViewModel>> CombatEntries;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|MatchResult")
	TArray<TObjectPtr<UNF_MatchResultEntryViewModel>> BossEntries;
private:
	void RefreshCanReturn();
	void RebuildBoards(const TArray<FNF_MatchPlayerResult>& Records, int32 LocalPlayerId);
	// 옷/미니맵과 같은 TeamColorMap에서 팀 색을 찾는다. 없으면 흰색.
	FLinearColor FindTeamColor(int32 TeamId);
	
	// "1팀" 부분. 팀 정보가 없으면 빈 텍스트.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|MatchResult", meta = (AllowPrivateAccess = "true"))
	FText TeamText;

	// "승리" / "패배" / "매치 취소" / "팀 결과 확인 중"
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|MatchResult", meta = (AllowPrivateAccess = "true"))
	FText OutcomeText;

	// TeamText의 ColorAndOpacity에 바인딩하는 팀 상징색.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|MatchResult", meta = (AllowPrivateAccess = "true"))
	FSlateColor TeamTextColor = FSlateColor(FLinearColor::White);

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|MatchResult", meta = (AllowPrivateAccess = "true"))
	bool bCanReturn = false;

	UPROPERTY(Transient)
	TObjectPtr<UNF_PlayerCosmeticDataAsset> TeamColorDataAsset;

	bool bHasResult = false;
	bool bReturnPending = false;
};
