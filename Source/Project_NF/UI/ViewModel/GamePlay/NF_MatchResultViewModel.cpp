#include "UI/ViewModel/GamePlay/NF_MatchResultViewModel.h"
#include "Algo/Sort.h"

namespace
{
	FText MakeMatchRankText(int32 Rank, int32 PlayersAtRank)
	{
		if (Rank == 0)
		{
			return FText::FromString(TEXT("—"));
		}

		if (PlayersAtRank > 1)
		{
			return FText::Format(NSLOCTEXT("NFMatchResult", "SharedRank", "공동 {0}위"), FText::AsNumber(Rank));
		}

		return FText::Format(NSLOCTEXT("NFMatchResult", "Rank", "{0}위"), FText::AsNumber(Rank));
	}
}


void UNF_MatchResultViewModel::ApplyResult(const FNF_MatchResult& Result, const int32 LocalTeamId, const int32 LocalPlayerId)
{
	FText NewText;
	bHasResult = false;

	if (Result.Outcome == ENF_MatchOutcome::Aborted)
	{
		NewText = NSLOCTEXT("NFMatchResult", "Aborted", "매치 취소");
		bHasResult = true;
	}
	else if (Result.Outcome == ENF_MatchOutcome::Victory && Result.WinningTeamId > 0)
	{
		bHasResult = true;
		if (LocalTeamId <= 0)
		{
			NewText = NSLOCTEXT("NFMatchResult", "WaitingTeam", "팀 결과 확인 중");
		}
		else if (LocalTeamId == Result.WinningTeamId)
		{
			NewText = FText::Format(NSLOCTEXT("NFMatchResult", "Victory", "<Team>{0}팀</> 승리"), FText::AsNumber(LocalTeamId));
		}
		else
		{
			NewText = FText::Format(NSLOCTEXT("NFMatchResult", "Defeat", "<TeamDefeat>{0}팀</> 패배"), FText::AsNumber(LocalTeamId));
		}
	}

	// 팀 정보가 늦게 도착해 재적용되어도 진행 중인 복귀 요청은 유지한다.
	UE_MVVM_SET_PROPERTY_VALUE(ResultText, NewText);
	RebuildBoards(Result.PlayerResults, LocalPlayerId);
	RefreshCanReturn();
}

void UNF_MatchResultViewModel::SetReturnPending(const bool bPending)
{
	bReturnPending = bPending;
	RefreshCanReturn();
}

void UNF_MatchResultViewModel::RefreshCanReturn()
{
	UE_MVVM_SET_PROPERTY_VALUE(bCanReturn, bHasResult && !bReturnPending);
}

void UNF_MatchResultViewModel::RebuildBoards(const TArray<FNF_MatchPlayerResult>& Records, const int32 LocalPlayerId)
{
	CombatEntries.Reset(Records.Num());
	BossEntries.Reset(Records.Num());

	TMap<int32, int32> CombatRankCounts;
	TMap<int32, int32> BossRankCounts;

	for (const FNF_MatchPlayerResult& Row : Records)
	{
		++CombatRankCounts.FindOrAdd(Row.CombatRank);

		if (Row.BossRank > 0)
		{
			++BossRankCounts.FindOrAdd(Row.BossRank);
		}
	}

	FNumberFormattingOptions DamageFormat;
	DamageFormat.SetMinimumFractionalDigits(2);
	DamageFormat.SetMaximumFractionalDigits(2);

	for (const FNF_MatchPlayerResult& Row : Records)
	{
		UNF_MatchResultEntryViewModel* Entry =NewObject<UNF_MatchResultEntryViewModel>(this);

		Entry->Record = Row;
		Entry->CombatRankText = MakeMatchRankText(Row.CombatRank, CombatRankCounts.FindRef(Row.CombatRank));
		Entry->BossRankText = MakeMatchRankText(Row.BossRank, BossRankCounts.FindRef(Row.BossRank));
		Entry->BossDamageText = FText::AsNumber(Row.BossDamageHundredths / 100.0, &DamageFormat);
		Entry->bIsLocalPlayer = LocalPlayerId != INDEX_NONE && Row.PlayerId == LocalPlayerId;

		CombatEntries.Add(Entry);
		BossEntries.Add(Entry);
	}

	Algo::Sort(CombatEntries, [](
		const TObjectPtr<UNF_MatchResultEntryViewModel>& Left,const TObjectPtr<UNF_MatchResultEntryViewModel>& Right)
		{
			if (Left->Record.CombatScore == Right->Record.CombatScore)
			{
				return Left->Record.PlayerId < Right->Record.PlayerId;
			}

			return Left->Record.CombatScore > Right->Record.CombatScore;
		});

	Algo::Sort(BossEntries, [](
		const TObjectPtr<UNF_MatchResultEntryViewModel>& Left,const TObjectPtr<UNF_MatchResultEntryViewModel>& Right)
		{
			if (Left->Record.BossDamageHundredths == Right->Record.BossDamageHundredths)
			{
				return Left->Record.PlayerId < Right->Record.PlayerId;
			}

			return Left->Record.BossDamageHundredths > Right->Record.BossDamageHundredths;
		});

	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(CombatEntries);
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(BossEntries);
}
