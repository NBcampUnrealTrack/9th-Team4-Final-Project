#pragma once
#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "NFGE_SkillCooldown.generated.h"

// 시간은 SetByCaller, 스킬 식별 태그는 적용하는 Spec의 DynamicGrantedTags로 받는다.
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGE_SkillCooldown : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UNFGE_SkillCooldown();
};
