#pragma once
#include "NFGA_Stealth.h"
#include "GamePlay/Skill/Active/Utility/MeleeStun/NFGA_MeleeStun.h"
#include "NFGA_DamageReduction.h"
#include "GamePlay/Skill/Active/Search/Drone/NFGA_Drone.h"
#include "NFGA_TacticalSkills.generated.h"

// Compatibility type only. Concrete skills directly inherit ActiveSkillBase.
UCLASS(Abstract, NotBlueprintable)
class PROJECT_NF_API UNFGA_TacticalSkillBase : public UNFGA_ActiveSkillBase
{
 GENERATED_BODY()
};
