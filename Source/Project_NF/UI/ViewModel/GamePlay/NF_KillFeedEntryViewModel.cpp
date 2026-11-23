#include "UI/ViewModel/GamePlay/NF_KillFeedEntryViewModel.h"

void UNF_KillFeedEntryViewModel::InitializeEntry(const FNF_KillFeedEntry& Entry, double InExpireTime)
{
	const FText TeamFormat = NSLOCTEXT("NFKillFeed", "TeamFormat", "Team {0}");
	const FText NewKillerTeamText = FText::Format(TeamFormat, FText::AsNumber(Entry.KillerTeamId));
	const FText NewVictimTeamText = FText::Format(TeamFormat, FText::AsNumber(Entry.VictimTeamId));
	const FText NewKillerNameText = FText::FromString(Entry.KillerName);
	const FText NewVictimNameText = FText::FromString(Entry.VictimName);

	UE_MVVM_SET_PROPERTY_VALUE(KillerTeamText, NewKillerTeamText);
	UE_MVVM_SET_PROPERTY_VALUE(KillerNameText, NewKillerNameText);
	UE_MVVM_SET_PROPERTY_VALUE(VictimTeamText, NewVictimTeamText);
	UE_MVVM_SET_PROPERTY_VALUE(VictimNameText, NewVictimNameText);

	ExpireTime = InExpireTime;
}
