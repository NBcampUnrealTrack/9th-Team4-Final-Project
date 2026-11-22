#pragma once
#include "GamePlay/Combat/Skill/Active/Utility/NFGA_Stealth.h"
#include "GamePlay/Combat/Skill/Active/Utility/NFGA_MeleeStun.h"
#include "GamePlay/Combat/Skill/Active/Utility/NFGA_DamageReduction.h"
#include "GamePlay/Combat/Skill/Active/Utility/NFGA_Drone.h"
#include "NFGA_TacticalSkills.generated.h"

// Compatibility type only. Concrete skills directly inherit ActiveSkillBase.
UCLASS(Abstract, NotBlueprintable)
class PROJECT_NF_API UNFGA_TacticalSkillBase : public UNFGA_ActiveSkillBase
{
 GENERATED_BODY()
};
