#include "UI/ViewModel/GamePlay/NF_MatchResultViewModel.h"
#include "Algo/Sort.h"
#include "Player/Data/NF_PlayerCosmeticDataAsset.h"
#include "UI/Minimap/NF_MinimapSettings.h"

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
	FText NewTeamText;
	FText NewOutcomeText;
	FSlateColor NewTeamColor = FSlateColor(FLinearColor::White);
	bHasResult = false;

	if (Result.Outcome == ENF_MatchOutcome::Aborted)
	{
		// 팀 글자 자리(TXT_Team)에 회색으로 표시한다.
		NewTeamText = NSLOCTEXT("NFMatchResult", "Aborted", "매치 종료");
		NewTeamColor = FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f, 1.0f));
		bHasResult = true;
	}
	else if (Result.Outcome == ENF_MatchOutcome::Victory && Result.WinningTeamId > 0)
	{
		bHasResult = true;
		if (LocalTeamId <= 0)
		{
			NewOutcomeText = NSLOCTEXT("NFMatchResult", "WaitingTeam", "팀 결과 확인 중");
		}
		else
		{
			NewTeamText = FText::Format(NSLOCTEXT("NFMatchResult", "TeamName", "{0}팀"), FText::AsNumber(LocalTeamId));
			NewTeamColor = FSlateColor(FindTeamColor(LocalTeamId));

			if (LocalTeamId == Result.WinningTeamId)
			{
				NewOutcomeText = NSLOCTEXT("NFMatchResult", "VictoryWord", " 승리");
			}
			else
			{
				NewOutcomeText = NSLOCTEXT("NFMatchResult", "DefeatWord", " 패배");
			}
		}
	}

	// 팀 정보가 늦게 도착해 재적용되어도 진행 중인 복귀 요청은 유지한다.
	UE_MVVM_SET_PROPERTY_VALUE(TeamText, NewTeamText);
	UE_MVVM_SET_PROPERTY_VALUE(OutcomeText, NewOutcomeText);
	UE_MVVM_SET_PROPERTY_VALUE(TeamTextColor, NewTeamColor);
	RebuildBoards(Result.PlayerResults, LocalPlayerId);
	RefreshCanReturn();
}

FLinearColor UNF_MatchResultViewModel::FindTeamColor(const int32 TeamId)
{
	if (!IsValid(TeamColorDataAsset))
	{
		TeamColorDataAsset = GetDefault<UNF_MinimapSettings>()->TeamColorDataAsset.LoadSynchronous();
	}

	if (IsValid(TeamColorDataAsset))
	{
		if (const FLinearColor* Color = TeamColorDataAsset->TeamColorMap.Find(TeamId))
		{
			return *Color;
		}
	}

	return FLinearColor::White;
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
		Entry->TeamColor = FSlateColor(FindTeamColor(Row.TeamId));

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
