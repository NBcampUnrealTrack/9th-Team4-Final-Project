#include "UI/ViewModel/GamePlay/NF_KillFeedEntryViewModel.h"

namespace NFKillFeedColors
{
	const FLinearColor Default = FLinearColor::White;
	const FLinearColor LocalKiller = FLinearColor(0.2f, 0.65f, 1.0f, 1.0f);
	const FLinearColor LocalVictim = FLinearColor(1.0f, 0.22f, 0.22f, 1.0f);
}

void UNF_KillFeedEntryViewModel::InitializeEntry(const FNF_KillFeedEntry& Entry, double InExpireTime, int32 LocalPlayerId)
{
	const bool bHasLocalPlayer = LocalPlayerId != INDEX_NONE;
	const bool bLocalIsKiller = bHasLocalPlayer && Entry.KillerPlayerId == LocalPlayerId;
	const bool bLocalIsVictim = bHasLocalPlayer && Entry.VictimPlayerId == LocalPlayerId;
	const FSlateColor NewKillerNameColor(bLocalIsKiller ? NFKillFeedColors::LocalKiller : NFKillFeedColors::Default);
	const FSlateColor NewVictimNameColor(bLocalIsVictim ? NFKillFeedColors::LocalVictim : NFKillFeedColors::Default);

	const FText NewKillerTeamText = FText::AsNumber(Entry.KillerTeamId);
	const FText NewVictimTeamText = FText::AsNumber(Entry.VictimTeamId);
	const FText NewKillerNameText = FText::FromString(Entry.KillerName);
	const FText NewVictimNameText = FText::FromString(Entry.VictimName);

	UE_MVVM_SET_PROPERTY_VALUE(KillerTeamText, NewKillerTeamText);
	UE_MVVM_SET_PROPERTY_VALUE(KillerNameText, NewKillerNameText);
	UE_MVVM_SET_PROPERTY_VALUE(VictimTeamText, NewVictimTeamText);
	UE_MVVM_SET_PROPERTY_VALUE(VictimNameText, NewVictimNameText);
	UE_MVVM_SET_PROPERTY_VALUE(KillerNameColor, NewKillerNameColor);
	UE_MVVM_SET_PROPERTY_VALUE(VictimNameColor, NewVictimNameColor);
	
	ExpireTime = InExpireTime;
}
