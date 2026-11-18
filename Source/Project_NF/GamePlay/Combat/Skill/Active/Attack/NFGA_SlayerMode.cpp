#include "NFGA_SlayerMode.h"

#include "GAS/Tags/NFTag_Player.h"

UNFGA_SlayerMode::UNFGA_SlayerMode()
{
	//TODO 해당 구문은 지우셔도 상관 없지만 슬레이어모드가 지속 될 동안은 NFTag_Player::Player_State_SlayerMode 이 tag가 반드시 필요합니다.
	ActivationOwnedTags.AddTag(NFTag_Player::Player_State_SlayerMode);
}
