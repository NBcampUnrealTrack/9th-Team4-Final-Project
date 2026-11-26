#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_RecoilReduction.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "TimerManager.h"

UNFGA_RecoilReduction::UNFGA_RecoilReduction()
{
	GetMutableSkillDefaults().SkillType = ENF_SkillType::Passive;
	GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Attack;
	GetMutableSkillDefaults().SkillActivationMethod = ENF_SkillActivationMethod::OnGranted;
	GetMutablePassiveDefaults().bActivatePassiveOnGrant = false;
}

void UNFGA_RecoilReduction::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(ActorInfo, Spec);
	StartObserving();
}

void UNFGA_RecoilReduction::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec);
	StartObserving();
}

void UNFGA_RecoilReduction::OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	StopObserving();
	Super::OnRemoveAbility(ActorInfo, Spec);
}

void UNFGA_RecoilReduction::StartObserving()
{
	StopObserving();
	const auto* Info = GetCurrentActorInfo();
	auto* ASC = GetAbilitySystemComponentFromActorInfo();
	const auto* Spec = ASC ? ASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	if (!Info || !Info->IsNetAuthority() || !GetWorld() || !GetPassiveData()
		|| !Spec || Spec->GetPrimaryInstance() != this) { return; }

	RefreshWeaponComponent();
	// 장착 이벤트는 즉시 반영하고, 늦게 생성되거나 교체된 무기 컴포넌트도 다시 연결한다.
	GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &ThisClass::RefreshWeaponComponent, .2f, true);
}

void UNFGA_RecoilReduction::StopObserving()
{
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(RefreshTimer); }
	if (auto* Weapons = WeaponComponent.Get()) { Weapons->OnEquippedWeaponChanged.Remove(WeaponChangedHandle); }
	WeaponChangedHandle.Reset();
	WeaponComponent.Reset();
	RestoreWeapon();
}

void UNFGA_RecoilReduction::RefreshWeaponComponent()
{
	auto* Avatar = GetAvatarActorFromActorInfo();
	auto* Desired = IsValid(Avatar) ? Avatar->FindComponentByClass<UNF_WeaponComponent>() : nullptr;
	if (WeaponComponent.Get() != Desired)
	{
		if (auto* Previous = WeaponComponent.Get()) { Previous->OnEquippedWeaponChanged.Remove(WeaponChangedHandle); }
		WeaponChangedHandle.Reset();
		RestoreWeapon();
		WeaponComponent = Desired;
		if (Desired)
		{
			WeaponChangedHandle = Desired->OnEquippedWeaponChanged.AddUObject(this, &ThisClass::HandleWeaponChanged);
		}
	}
	HandleWeaponChanged(Desired ? Desired->GetEquippedWeapon() : nullptr);
}

void UNFGA_RecoilReduction::HandleWeaponChanged(ANF_WeaponBase* NewWeapon)
{
	if (AppliedWeapon.Get() == NewWeapon) { return; }
	RestoreWeapon();
	if (!IsValid(NewWeapon) || !NewWeapon->HasAuthority() || !FMath::IsFinite(RecoilReductionPercent)) { return; }

	OriginalMultiplier = NewWeapon->GetRecoilMultiplier();
	AppliedMultiplier = OriginalMultiplier * (1.f - FMath::Clamp(RecoilReductionPercent, 0.f, 100.f) / 100.f);
	AppliedWeapon = NewWeapon;
	NewWeapon->SetRecoilMultiplier(AppliedMultiplier);
}

void UNFGA_RecoilReduction::RestoreWeapon()
{
	if (auto* Weapon = AppliedWeapon.Get())
	{
		// 다른 시스템이 이후 직접 설정한 배율은 덮어쓰지 않는다.
		if (Weapon->GetRecoilMultiplier() == AppliedMultiplier) { Weapon->SetRecoilMultiplier(OriginalMultiplier); }
	}
	AppliedWeapon.Reset();
}
