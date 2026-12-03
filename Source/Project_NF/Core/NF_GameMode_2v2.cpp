#include "Core/NF_GameMode_2v2.h"

ANF_GameMode_2v2::ANF_GameMode_2v2()
{
	MatchDefinition.QueueId = FName(TEXT("duo_4"));
	MatchDefinition.DisplayName = NSLOCTEXT("NFMatch", "Duo2v2", "2v2");
	MatchDefinition.TeamCount = 2;
	MatchDefinition.PlayersPerTeam = 2;
	MatchDefinition.PlayerCount = MatchDefinition.TeamCount * MatchDefinition.PlayersPerTeam;
	MatchDefinition.MaxPartySize = 2;
}
