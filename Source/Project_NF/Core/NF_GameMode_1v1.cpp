#include "Core/NF_GameMode_1v1.h"

ANF_GameMode_1v1::ANF_GameMode_1v1()
{
	MatchDefinition.QueueId = FName(TEXT("duel_2"));
	MatchDefinition.DisplayName = NSLOCTEXT("NFMatch", "Duel1v1", "1v1");
	MatchDefinition.TeamCount = 2;
	MatchDefinition.PlayersPerTeam = 1;
	MatchDefinition.PlayerCount = MatchDefinition.TeamCount * MatchDefinition.PlayersPerTeam;
	MatchDefinition.MaxPartySize = 1;
}
