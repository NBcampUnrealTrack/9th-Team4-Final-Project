#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Common/Data/Struct/NF_MatchResult.h"
#include "NF_MatchOutcomeTextDataAsset.generated.h"

// 매치 종료 팝업(승리/패배/매치 종료)에 쓰는 문구를 한곳에서 관리한다.
// 색과 배너 텍스처는 위젯 BP(NF_MatchOutcomePopupWidget)의 Class Defaults에서 관리한다.
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_MatchOutcomeTextDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// 비정상 종료 사유에 맞는 부제목. 맵에 없거나 비어 있으면 AbortedSubtitle.
	FText GetAbortedSubtitle(const ENF_MatchEndReason EndReason) const
	{
		if (const FText* ReasonSubtitle = AbortedReasonSubtitles.Find(EndReason))
		{
			if (!ReasonSubtitle->IsEmpty())
			{
				return *ReasonSubtitle;
			}
		}
		return AbortedSubtitle;
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|OutcomeText|Victory")
	FText VictoryTitle = NSLOCTEXT("NFOutcomePopup", "VictoryTitle", "승리");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|OutcomeText|Victory", meta = (MultiLine = "true"))
	FText VictorySubtitle = NSLOCTEXT("NFOutcomePopup", "VictorySubtitle", "탈출에 성공했습니다.");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|OutcomeText|Defeat")
	FText DefeatTitle = NSLOCTEXT("NFOutcomePopup", "DefeatTitle", "패배");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|OutcomeText|Defeat", meta = (MultiLine = "true"))
	FText DefeatSubtitle = NSLOCTEXT("NFOutcomePopup", "DefeatSubtitle", "다른 팀이 먼저 탈출했습니다.");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|OutcomeText|Aborted")
	FText AbortedTitle = NSLOCTEXT("NFOutcomePopup", "AbortedTitle", "매치 종료");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|OutcomeText|Aborted", meta = (MultiLine = "true"))
	FText AbortedSubtitle = NSLOCTEXT("NFOutcomePopup", "AbortedSubtitle", "매치가 비정상적으로 종료되었습니다.");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|OutcomeText|Aborted", meta = (MultiLine = "true"))
	TMap<ENF_MatchEndReason, FText> AbortedReasonSubtitles =
	{
		{ENF_MatchEndReason::WaitingPlayersTimeout, NSLOCTEXT("NFOutcomePopup", "AbortedWaitingPlayers", "제한시간 안에 모든 참가자가 접속하지 않았습니다.")},
		{ENF_MatchEndReason::WaitingTeamsTimeout, NSLOCTEXT("NFOutcomePopup", "AbortedWaitingTeams", "제한시간 안에 팀 배정이 완료되지 않았습니다.")},
		{ENF_MatchEndReason::WaitingInitializationTimeout, NSLOCTEXT("NFOutcomePopup", "AbortedWaitingInit", "제한시간 안에 매치 준비가 완료되지 않았습니다.")},
		{ENF_MatchEndReason::DepartureLimit, NSLOCTEXT("NFOutcomePopup", "AbortedDeparture", "이탈한 참가자가 많아 매치가 중단되었습니다.")},
		{ENF_MatchEndReason::RuntimeFailure, NSLOCTEXT("NFOutcomePopup", "AbortedRuntimeFailure", "서버 오류로 매치가 중단되었습니다.")}
	};
};
