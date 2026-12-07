#include "NFGE_TacticalSkills.h"
#include "AbilitySystemComponent.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"
#include "Common/GAS/Tags/NFTag_Monster.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"

namespace NFTacticalTags
{
 UE_DEFINE_GAMEPLAY_TAG(Stealth, "State.Buff.MinimapStealth");
 UE_DEFINE_GAMEPLAY_TAG(DamageReduction, "State.Buff.SkillDamageReduction");
 UE_DEFINE_GAMEPLAY_TAG(ReductionAmount, "Data.Skill.DamageReduction");
 UE_DEFINE_GAMEPLAY_TAG(Duration, "Data.Skill.StatusDuration");
}
namespace
{
 void Configure(UGameplayEffect* Effect, UTargetTagsGameplayEffectComponent* Tags, FGameplayTag Tag)
 {
  Effect->DurationPolicy = EGameplayEffectDurationType::HasDuration;
  FSetByCallerFloat Duration; Duration.DataTag = NFTacticalTags::Duration;
  Effect->DurationMagnitude = FGameplayEffectModifierMagnitude(Duration);
  FInheritedTagContainer Changes; Changes.AddTag(Tag);
  if (Tag == NFTag_BossCombat::State_Stunned) Changes.AddTag(NFTag_Monster::State_Monster_Stunned);
  Tags->SetAndApplyTargetTagChanges(Changes);
 }
}
UNFGE_Stealth::UNFGE_Stealth()
{
 auto* Tags = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("StealthTags"));
 GEComponents.Add(Tags); Configure(this, Tags, NFTacticalTags::Stealth);
}
UNFGE_DamageReduction::UNFGE_DamageReduction()
{
 auto* Tags = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("ProtectionTags"));
 GEComponents.Add(Tags); Configure(this, Tags, NFTacticalTags::DamageReduction);
}
UNFGE_MeleeStun::UNFGE_MeleeStun()
{
 auto* Tags = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("StunTags"));
 GEComponents.Add(Tags); Configure(this, Tags, NFTag_BossCombat::State_Stunned);
}
float NFGetSkillDamageMultiplier(const UAbilitySystemComponent* ASC)
{
 if (!ASC) return 1.f;
 FGameplayTagContainer Tags; Tags.AddTag(NFTacticalTags::DamageReduction);
 float Rate = 0.f;
 for (const FActiveGameplayEffectHandle Handle : ASC->GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(Tags)))
 {
  const FActiveGameplayEffect* Effect = ASC->GetActiveGameplayEffect(Handle);
  if (!Effect) continue;
  const float Value = Effect->Spec.GetSetByCallerMagnitude(NFTacticalTags::ReductionAmount, false, 0.f);
  if (FMath::IsFinite(Value)) Rate = FMath::Max(Rate, FMath::Clamp(Value, 0.f, 1.f));
 }
 return 1.f - Rate;
}
