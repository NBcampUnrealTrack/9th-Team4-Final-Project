#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_ReservePower.h"
#include "GamePlay/BuildSystem/Player/NF_BuildComponent.h"
#include "GameFramework/Actor.h"

UNFGA_ReservePower::UNFGA_ReservePower()
{
	GetMutableSkillDefaults().SkillType = ENF_SkillType::Passive;
	GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Attack;
	GetMutableSkillDefaults().SkillActivationMethod = ENF_SkillActivationMethod::OnGranted;
	GetMutablePassiveDefaults().bActivatePassiveOnGrant = false;
}

float UNFGA_ReservePower::GetDamageBonusPercent() const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!IsValid(Avatar) || GetSkillType() != ENF_SkillType::Passive
		|| !FMath::IsFinite(DamageBonusPercentPerCost) || DamageBonusPercentPerCost <= 0.f)
	{
		return 0.f;
	}

	const double Percent = static_cast<double>(GetRemainingCost()) * DamageBonusPercentPerCost;
	return static_cast<float>(FMath::Min(Percent, static_cast<double>(MAX_flt)));
}

int32 UNFGA_ReservePower::GetRemainingCost() const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	const auto* Build = IsValid(Avatar) ? Avatar->FindComponentByClass<UNF_BuildComponent>() : nullptr;
	if (!Build)
	{
		return 0;
	}

	const int32 CostLimit = Build->GetCurrentCostToInteractedPlayer();
	if (CostLimit <= 0)
	{
		return 0;
	}

	TArray<int32> ItemCosts;
	for (const FNF_BuildSelection& Selection : Build->GetCurrentBuild())
	{
		FNF_BuildItemData ItemData;
		if (!Build->ResolveItemData(Selection.ItemId, ItemData))
		{
			return 0;
		}
		ItemCosts.Add(ItemData.Cost);
	}

	return CalculateRemainingCost(CostLimit, ItemCosts);
}

int32 UNFGA_ReservePower::CalculateRemainingCost(int32 CostLimit, TConstArrayView<int32> ItemCosts)
{
	if (CostLimit <= 0) { return 0; }
	int64 UsedCost = 0;
	for (const int32 Cost : ItemCosts)
	{
		// 원본을 읽지 못한 항목을 무료로 취급하지 않는다.
		if (Cost < 0) { return 0; }
		UsedCost += Cost;
	}
	return static_cast<int32>(FMath::Max<int64>(0, static_cast<int64>(CostLimit) - UsedCost));
}
