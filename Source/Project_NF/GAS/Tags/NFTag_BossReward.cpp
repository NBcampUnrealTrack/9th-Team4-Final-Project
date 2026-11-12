#include "NFTag_BossReward.h"

namespace NFTag_BossReward
{
	// @Owner: 지우 | 2026-10-21
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(
		Data_Reward_BossContributionRecovery,
		"Data.Reward.BossContributionRecovery",
		"보스 피해 기여도에 따른 체력 회복량");
	
	// @Owner: <작성자 이름> | 2026-10-21
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_KeyHolder,"State.KeyHolder","보스 막타 보상으로 탈출 열쇠를 보유한 상태");
	
	// @Owner: 지우 | 2026-11-12
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(
		State_Debuff_LowestContributionPenalty,
		"State.Debuff.LowestContributionPenalty", 
		"보스 피해 기여도가 제일 낮은 팀에게 적용되는 최대 실드 감소 디버프");
}
	
