#pragma once

#include "CoreMinimal.h"
#include "Common/Data/Struct/NF_MatchPlayerResult.h"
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

	// 이름 글자색. 옷/미니맵과 같은 TeamColorMap의 팀 상징색(없으면 흰색).
	UPROPERTY(BlueprintReadOnly, Category = "NF|MatchResult")
	FSlateColor TeamColor = FSlateColor(FLinearColor::White);

	// 이 행이 로컬 플레이어 본인인지. 결과 Row의 본인 하이라이트 표시에 사용한다.
	UPROPERTY(BlueprintReadOnly, Category = "NF|MatchResult")
	bool bIsLocalPlayer = false;
};