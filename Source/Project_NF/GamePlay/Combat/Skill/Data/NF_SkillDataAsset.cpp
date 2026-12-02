#include "GamePlay/Combat/Skill/Data/NF_SkillDataAsset.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "GamePlay/Combat/Skill/Active/NFGA_ActiveSkillBase.h"
#include "GamePlay/Combat/Skill/Passive/NFGA_PassiveSkillBase.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillExecutionActor.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillVisualActor.h"
#include "GAS/Tags/NFTag_Skill.h"
#include "GAS/Tags/NFTag_Cooldown.h"
#include "Project_NF.h"

UNF_ActiveSkillDataAsset::UNF_ActiveSkillDataAsset()
{
	SkillType = ENF_SkillType::Active;
	PreviewData.DisplayRadius = 300.f;
	FNF_SkillStateRule EMP;
	EMP.StateTag = NFTag_Skill::State_Debuff_EMP;
	EMP.bForceCancel = true;
	StateRules.Add(EMP);
}

UNF_PassiveSkillDataAsset::UNF_PassiveSkillDataAsset()
{
	SkillType = ENF_SkillType::Passive;
	SkillActivationMethod = ENF_SkillActivationMethod::OnGranted;
}

void UNF_SkillDataAsset::GetBuildItemStatLines(TArray<FText>& OutLines) const
{
	float DisplayCooldown = CooldownDuration;
	bool bHasCooldown = bUseSharedCooldown && HasValidCooldownSettings();
	if (!bUseSharedCooldown && AbilityClass)
	{
		const UNFGA_SkillBase* Ability = AbilityClass->GetDefaultObject<UNFGA_SkillBase>();
		FGameplayTag Cooldown;
		bHasCooldown = Ability &&
			Ability->ReadLegacyCooldown(AbilityLevel, DisplayCooldown, Cooldown);
	}
	if (bHasCooldown && FMath::IsFinite(DisplayCooldown) && DisplayCooldown > 0.f)
	{
		OutLines.Add(FText::Format(FText::FromString(TEXT("쿨타임 {0}초")), FText::AsNumber(DisplayCooldown)));
	}

	if (const UNF_ActiveSkillDataAsset* Active = Cast<UNF_ActiveSkillDataAsset>(this))
	{
		if (Active->CastTime > 0.f)
		{
			OutLines.Add(FText::Format(FText::FromString(TEXT("시전 시간 {0}초")), FText::AsNumber(Active->CastTime)));
		}
		if (Active->ExecutionMode == ENF_SkillExecutionMode::Timed && Active->ExecutionDuration > 0.f)
		{
			OutLines.Add(FText::Format(FText::FromString(TEXT("지속 시간 {0}초")), FText::AsNumber(Active->ExecutionDuration)));
		}
	}
}

bool UNF_ActiveSkillDataAsset::GetCastExecutionNotifyTime(float& OutTime) const
{
	if (!CastMontage || CastMontageExecutionNotify.IsNone()) { return false; }
	const int32 Section = CastMontageStartSection.IsNone() ? INDEX_NONE : CastMontage->GetSectionIndex(CastMontageStartSection);
	if (!CastMontageStartSection.IsNone() && Section == INDEX_NONE) { return false; }
	float Start = 0.f;
	float End = 0.f;
	if (Section != INDEX_NONE) { CastMontage->GetSectionStartAndEndTime(Section, Start, End); }
	int32 Matches = 0;
	for (const FAnimNotifyEvent& Notify : CastMontage->Notifies)
	{
		// 몽타주 트랙의 Add Notify > New Notify로 만든 이름 있는 단발 알림만 사용한다.
		if (!Notify.Notify && !Notify.NotifyStateClass && Notify.NotifyName == CastMontageExecutionNotify
			&& Notify.GetTime() >= Start && Notify.GetTime() < CastMontage->GetPlayLength())
		{
			OutTime = Notify.GetTime();
			++Matches;
		}
	}
	return Matches == 1;
}

bool UNF_ActiveSkillDataAsset::HasValidMontageCompletionSettings() const
{
	if (!bExecuteAfterCastMontage && !bExecuteOnCastMontageNotify) { return true; }
	float NotifyTime = 0.f;
	if (bExecuteOnCastMontageNotify && (bExecuteAfterCastMontage || ExecutionMode != ENF_SkillExecutionMode::Instant
		|| !GetCastExecutionNotifyTime(NotifyTime))) { return false; }
	if (!CastMontage || bLoopCastMontage || CastMontage->HasRootMotion() || !CastMontage->bEnableAutoBlendOut
		|| !FMath::IsFinite(CastMontage->RateScale) || CastMontage->RateScale <= 0.f
		|| !FMath::IsFinite(CastMontage->GetPlayLength()) || CastMontage->GetPlayLength() <= 0.f
		|| !FMath::IsFinite(CastMontagePlayRate) || CastMontagePlayRate <= 0.f) { return false; }
	const int32 StartIndex = CastMontageStartSection.IsNone() ? 0 : CastMontage->GetSectionIndex(CastMontageStartSection);
	if (!CastMontageStartSection.IsNone() && StartIndex == INDEX_NONE) { return false; }
	// The replicated cosmetic clock follows linear playback. Reject asset section loops/jumps for this mode.
	for (int32 Index = StartIndex; Index < CastMontage->CompositeSections.Num(); ++Index)
	{
		const FName ExpectedNext = Index + 1 < CastMontage->CompositeSections.Num()
			? CastMontage->GetSectionName(Index + 1) : NAME_None;
		if (CastMontage->CompositeSections[Index].NextSectionName != ExpectedNext) { return false; }
	}
	return true;
}

bool UNF_SkillDataAsset::HasValidSettings() const
{
	if (!AbilityClass || AbilityClass->HasAnyClassFlags(CLASS_Abstract) || AbilityLevel < 1 || BuildCost < 0 || !HasValidCooldownSettings()) { return false; }
	if (const auto* Active = Cast<UNF_ActiveSkillDataAsset>(this))
	{
		return AbilityClass->IsChildOf(UNFGA_ActiveSkillBase::StaticClass())
			&& Active->HasValidMontageCompletionSettings()
			&& FMath::IsFinite(Active->CastTime) && Active->CastTime >= 0.f
			&& FMath::IsFinite(Active->ExecutionDuration) && Active->ExecutionDuration >= 0.f
			&& FMath::IsFinite(Active->CastMontagePlayRate) && Active->CastMontagePlayRate > 0.f
			&& (!Active->VisualSettings.VisualActorClass || Active->VisualSettings.IsValid())
			&& (!Active->ChargeVisual.ActorVisualSettings.VisualActorClass || Active->ChargeVisual.ActorVisualSettings.IsValid())
			&& (!Active->ExecutionActorClass || Active->ExecutionMode != ENF_SkillExecutionMode::Timed || Active->ExecutionDuration > 0.f);
	}
	if (IsA<UNF_PassiveSkillDataAsset>()) { return AbilityClass->IsChildOf(UNFGA_PassiveSkillBase::StaticClass()); }
	// An old common-only DA has no complete execution definition. Reject it instead of treating missing cost/settings as zero.
	return false;
}

bool UNF_SkillDataAsset::HasValidCooldownSettings() const
{
	if (!bUseSharedCooldown) { return true; }
	if (!FMath::IsFinite(CooldownDuration) || CooldownDuration < 0.f) { return false; }
	if (!CooldownTag.IsValid()) { return CooldownDuration == 0.f; }
	return CooldownTag != NFTag_Cooldown::Cooldown_Skill && CooldownTag.MatchesTag(NFTag_Cooldown::Cooldown_Skill);
}

void UNF_SkillDataAsset::ImportLegacyCooldown()
{
#if WITH_EDITOR
	if (bUseSharedCooldown || !AbilityClass) { return; }
	const auto* Ability = AbilityClass->GetDefaultObject<UNFGA_SkillBase>();
	float Duration;
	FGameplayTag Tag;
	if (!Ability || !Ability->ReadLegacyCooldown(AbilityLevel, Duration, Tag))
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[SkillCooldown] 자동 이전 생략: 고정 지속시간/단일 스킬 태그의 순수 쿨타임 GE인지 확인하세요. DA=%s"), *GetPathName());
		return;
	}
	Modify();
	CooldownDuration = Duration;
	CooldownTag = Tag;
	bUseSharedCooldown = true;
	MarkPackageDirty();
	UE_LOG(LogProject_NF, Log, TEXT("[SkillCooldown] DA 이전: %s / %.2f초 / %s (저장 필요)"), *GetPathName(), Duration, *Tag.ToString());
#endif
}

FGameplayAbilitySpecHandle UNF_SkillDataAsset::GrantTo(UAbilitySystemComponent* ASC, int32 InputID) const
{
	if (!IsValid(ASC) || !ASC->IsOwnerActorAuthoritative() || !HasValidSettings()
		|| (!IsA<UNF_ActiveSkillDataAsset>() && !IsA<UNF_PassiveSkillDataAsset>())) { return {}; }
	return ASC->GiveAbility(FGameplayAbilitySpec(AbilityClass, AbilityLevel, InputID, const_cast<UNF_SkillDataAsset*>(this)));
}

bool UNF_SkillDataAsset::GetBuildItemData_Implementation(FNF_BuildItemData& OutData) const
{
	OutData = FNF_BuildItemData();
	if (!HasValidSettings()) { return false; }
	FNF_BuildItemData Data;
	Data.ItemType = AbilityClass->IsChildOf(UNFGA_PassiveSkillBase::StaticClass())
		? ENF_ItemType::PassiveSkill : ENF_ItemType::ActiveSkill;
	Data.Cost = BuildCost;
	Data.AbilityClass = AbilityClass;
	Data.AbilityLevel = AbilityLevel;
	OutData = MoveTemp(Data);
	return true;
}
