#pragma once
#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "NativeGameplayTags.h"
#include "NFGE_TacticalSkills.generated.h"

class UAbilitySystemComponent;

namespace NFTacticalTags
{
 PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stealth);
 PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(DamageReduction);
 PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(ReductionAmount);
 PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Duration);
}

UCLASS()
class PROJECT_NF_API UNFGE_Stealth : public UGameplayEffect
{
 GENERATED_BODY()
public: UNFGE_Stealth();
};
UCLASS()
class PROJECT_NF_API UNFGE_DamageReduction : public UGameplayEffect
{
 GENERATED_BODY()
public: UNFGE_DamageReduction();
};
UCLASS()
class PROJECT_NF_API UNFGE_MeleeStun : public UGameplayEffect
{
 GENERATED_BODY()
public: UNFGE_MeleeStun();
};

// Multiple protection effects use the strongest rate, rather than adding up to immunity.
PROJECT_NF_API float NFGetSkillDamageMultiplier(const UAbilitySystemComponent* ASC);
