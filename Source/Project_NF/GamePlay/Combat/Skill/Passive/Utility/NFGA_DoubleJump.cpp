#include "GamePlay/Combat/Skill/Passive/Utility/NFGA_DoubleJump.h"
#include "GamePlay/Combat/Skill/Execution/NF_JumpCountEffect.h"
#include "GAS/Data/NF_SkillGEDataAsset.h"
#include "GAS/Manager/NF_GEManagerSubsystem.h"
#include "GAS/Tags/NFTag_Skill.h"
#include "GameFramework/Character.h"
#include "Project_NF.h"
#include "AbilitySystemComponent.h"

UNFGA_DoubleJump::UNFGA_DoubleJump()
{
	GetMutableSkillDefaults().SkillType = ENF_SkillType::Passive;
	GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Utility;
	GetMutableSkillDefaults().SkillActivationMethod = ENF_SkillActivationMethod::OnGranted;
	GetMutableSkillDefaults().BuildCost = 3;
	GetMutablePassiveDefaults().bActivatePassiveOnGrant = false;
	// Actual jump success must call NotifyPassiveTriggered; granting the skill is not a jump.
	GetMutablePassiveDefaults().ActivationCueTag = NFTag_Skill::GameplayCue_Skill_DoubleJump_Activate;
}

TArray<TSubclassOf<UGameplayEffect>> UNFGA_DoubleJump::GetPassiveEffectClasses() const
{
	auto Effects = Super::GetPassiveEffectClasses();
	// 기존 BP/DA가 이단 점프 태그 GE를 명시했다면 중복 적용하지 않는다.
	for (const auto& Effect : Effects)
	{
		if (Effect && Effect->GetDefaultObject<UGameplayEffect>()->GetGrantedTags().HasTag(NFTag_Skill::State_DoubleJumpEnabled)) { return Effects; }
	}
	const auto EffectClass = UNF_GEManagerSubsystem::FindEffect(GetAvatarActorFromActorInfo(), &UNF_SkillGEDataAsset::DoubleJumpEffectClass);
	if (EffectClass) { Effects.AddUnique(EffectClass); }
	else { UE_LOG(LogProject_NF, Error, TEXT("[DoubleJump] DA_NF_SkillGE.DoubleJumpEffectClass 조회 실패")); }
	return Effects;
}

void UNFGA_DoubleJump::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(ActorInfo, Spec); RefreshJumpRequest();
}

void UNFGA_DoubleJump::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec); RefreshJumpRequest();
}

void UNFGA_DoubleJump::OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	RemoveJumpRequest(); Super::OnRemoveAbility(ActorInfo, Spec);
}

void UNFGA_DoubleJump::RefreshJumpRequest()
{
	const auto* Info = GetCurrentActorInfo();
	if (!Info || !Info->IsNetAuthority()) { return; }
	auto* ASC = GetAbilitySystemComponentFromActorInfo();
	const FGameplayAbilitySpec* Spec = ASC ? ASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	if (!Spec || Spec->GetPrimaryInstance() != this) { return; }
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	if (Character == JumpAvatar.Get() && JumpEffect.IsValid() && JumpRequest.IsValid()) { return; }
	RemoveJumpRequest();
	if (!IsValid(Character) || Character->IsActorBeingDestroyed()) { return; }
	if (GetSkillType() != ENF_SkillType::Passive || MaxJumpCount < 2 || MaxJumpCount > 32)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[DoubleJump] Use Skill Type Passive and Max Jump Count 2..32: %s"), *GetName()); return;
	}
	JumpEffect = ANF_JumpCountEffect::FindOrCreate(Character);
	if (JumpEffect.IsValid())
	{
		JumpRequest = JumpEffect->AddRequest(MaxJumpCount, DoubleJumpZVelocity);
		JumpAvatar = Character;
	}
}

void UNFGA_DoubleJump::RemoveJumpRequest()
{
	if (JumpEffect.IsValid()) { JumpEffect->RemoveRequest(JumpRequest); }
	JumpEffect.Reset(); JumpAvatar.Reset(); JumpRequest.Invalidate();
}
