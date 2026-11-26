#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "NFGE_ShieldBreakerBonusDamage.generated.h"

// 기존 공격 처리 후 실드만 추가로 감소시킨다. 초과분을 HP 피해로 넘기지 않는다.
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGE_ShieldBreakerBonusDamage : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UNFGE_ShieldBreakerBonusDamage();
};
