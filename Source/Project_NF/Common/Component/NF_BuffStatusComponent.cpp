#include "NF_BuffStatusComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Common/GAS/GameplayEffect/NFGE_Bleed.h"
#include "Common/GAS/GameplayEffect/NFGE_TacticalSkills.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"
#include "Common/GAS/Tags/NFTag_BossReward.h"
#include "Common/GAS/Tags/NFTag_Skill.h"
#include "GamePlay/Skill/Passive/NFGA_PassiveSkillBase.h"
#include "Net/UnrealNetwork.h"

namespace
{
	struct FNF_TagStatusSource
	{
		FGameplayTag StateTag;
		bool bIsDebuff = false;
	};

	// 버프창에 그대로 전달할 ASC 상태 태그. 항목의 EffectTag는 이 상태 태그 자체다.
	const TArray<FNF_TagStatusSource>& GetTagStatusSources()
	{
		static const TArray<FNF_TagStatusSource> Sources = {
			{ NFTag_BossReward::State_KeyHolder, false },
			{ NFTag_BossReward::State_Debuff_LowestContributionPenalty, true },
			{ NFTacticalTags::DamageReduction, false },
			{ NFTag_BossCombat::State_Stunned, true },
		};
		return Sources;
	}

	// 태그를 부여한 GE 중 가장 늦게 끝나는 것을 시간 기준으로 쓴다.
	// GE 없이 직접 붙은 태그나 무기한 GE는 시간 표시 없이 유지한다.
	bool MakeTagStatus(const UAbilitySystemComponent& ASC, const FNF_TagStatusSource& Source, double Now, FNF_BuffStatusEntry& Entry)
	{
		if (!Source.StateTag.IsValid() || !ASC.HasMatchingGameplayTag(Source.StateTag)) { return false; }

		Entry.EffectTag = Source.StateTag;
		Entry.bActive = true;
		Entry.bIsDebuff = Source.bIsDebuff;
		Entry.StackCount = 1;
		Entry.MaxStackCount = 1;

		bool bHasTimedEffect = false;
		bool bHasInfiniteEffect = false;
		const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Source.StateTag));
		for (const FActiveGameplayEffectHandle& Handle : ASC.GetActiveEffects(Query))
		{
			const FActiveGameplayEffect* Active = ASC.GetActiveGameplayEffect(Handle);
			if (!Active || Active->bIsInhibited) { continue; }

			const float Duration = Active->GetDuration();
			if (Duration <= 0.f) { bHasInfiniteEffect = true; continue; }

			const double EndTime = Active->GetEndTime();
			if (EndTime > Entry.EndServerTime)
			{
				Entry.EndServerTime = EndTime;
				Entry.Duration = Duration;
			}
			bHasTimedEffect = true;
		}

		Entry.bInfinite = bHasInfiniteEffect || !bHasTimedEffect;
		if (Entry.bInfinite)
		{
			Entry.EndServerTime = 0.0;
			Entry.Duration = 0.f;
			return true;
		}
		return Entry.EndServerTime > Now;
	}
}

UNF_BuffStatusComponent::UNF_BuffStatusComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = .1f;
}

UNF_BuffStatusComponent* UNF_BuffStatusComponent::FindBuffStatusComponent(AActor* Actor)
{
	return IsValid(Actor) ? Actor->FindComponentByClass<UNF_BuffStatusComponent>() : nullptr;
}

UNF_BuffStatusComponent* UNF_BuffStatusComponent::EnsureForActor(AActor* Actor)
{
	if (!IsValid(Actor) || !Actor->HasAuthority() || Actor->IsActorBeingDestroyed()) { return nullptr; }
	if (auto* Existing = FindBuffStatusComponent(Actor)) { return Existing; }
	auto* Component = NewObject<UNF_BuffStatusComponent>(Actor);
	Actor->AddInstanceComponent(Component);
	Component->RegisterComponent();
	Actor->ForceNetUpdate();
	return Component;
}

void UNF_BuffStatusComponent::BeginPlay()
{
	Super::BeginPlay();
	SetComponentTickEnabled(GetOwner() && GetOwner()->HasAuthority());
	if (GetOwner() && GetOwner()->HasAuthority()) { RefreshStatuses(); }
}

void UNF_BuffStatusComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	RefreshStatuses();
}

double UNF_BuffStatusComponent::GetServerTime() const
{
	const auto* World = GetWorld();
	if (!World) { return 0.0; }
	if (const auto* State = World->GetGameState()) { return State->GetServerWorldTimeSeconds(); }
	return World->GetTimeSeconds();
}

float UNF_BuffStatusComponent::GetRemainingTime(const FNF_BuffStatusEntry& Status) const
{
	return Status.bActive && !Status.bInfinite
		? static_cast<float>(FMath::Max(0.0, Status.EndServerTime - GetServerTime())) : 0.f;
}

TArray<FNF_BuffStatusEntry> UNF_BuffStatusComponent::GetBuffStatuses() const
{
	TArray<FNF_BuffStatusEntry> Result;
	for (const auto& Status : Statuses)
	{
		if (Status.bActive && (Status.bInfinite || GetRemainingTime(Status) > 0.f)) { Result.Add(Status); }
	}
	return Result;
}

bool UNF_BuffStatusComponent::GetBuffStatus(FGameplayTag EffectTag, FNF_BuffStatusEntry& Status) const
{
	Status = FNF_BuffStatusEntry();
	for (const auto& Entry : GetBuffStatuses())
	{
		if (Entry.EffectTag == EffectTag) { Status = Entry; return true; }
	}
	return false;
}

void UNF_BuffStatusComponent::MergeStatus(TArray<FNF_BuffStatusEntry>& Entries, const FNF_BuffStatusEntry& Entry)
{
	if (!Entry.bActive || !Entry.EffectTag.IsValid() || Entry.StackCount <= 0) { return; }
	auto* Existing = Entries.FindByPredicate([&Entry](const auto& Item) { return Item.EffectTag == Entry.EffectTag; });
	if (!Existing) { Entries.Add(Entry); return; }
	Existing->StackCount = static_cast<int32>(FMath::Min<int64>(MAX_int32, static_cast<int64>(Existing->StackCount) + Entry.StackCount));
	Existing->MaxStackCount = static_cast<int32>(FMath::Min<int64>(MAX_int32, static_cast<int64>(Existing->MaxStackCount) + Entry.MaxStackCount));
	if (!Existing->bInfinite && (Entry.bInfinite || Entry.EndServerTime > Existing->EndServerTime))
	{
		Existing->EndServerTime = Entry.EndServerTime;
		Existing->Duration = Entry.Duration;
	}
	Existing->bInfinite |= Entry.bInfinite;
	if (Existing->bInfinite) { Existing->EndServerTime = 0.0; Existing->Duration = 0.f; }
}

void UNF_BuffStatusComponent::RefreshStatuses()
{
	auto* Owner = GetOwner();
	if (!IsValid(Owner) || !Owner->HasAuthority()) { return; }
	TArray<UAbilitySystemComponent*> ASCs;
	const auto Collect = [&ASCs](AActor* Actor)
	{
		if (!IsValid(Actor)) { return; }
		if (auto* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor)) { ASCs.AddUnique(ASC); }
		TArray<UAbilitySystemComponent*> Components;
		Actor->GetComponents(Components);
		for (auto* ASC : Components) { ASCs.AddUnique(ASC); }
	};
	Collect(Owner);
	if (const auto* Pawn = Cast<APawn>(Owner)) { Collect(Pawn->GetPlayerState()); }

	TArray<FNF_BuffStatusEntry> Next;
	const double Now = GetServerTime();
	for (auto* ASC : ASCs)
	{
		if (!IsValid(ASC) || ASC->GetAvatarActor_Direct() != Owner) { continue; }
		{
			FScopedAbilityListLock Lock(*ASC);
			for (const auto& Spec : ASC->GetActivatableAbilities())
			{
				if (Spec.PendingRemove || Spec.RemoveAfterActivation) { continue; }
				if (const auto* Passive = Cast<UNFGA_PassiveSkillBase>(Spec.GetPrimaryInstance()))
				{
					FNF_BuffStatusEntry Entry;
					if (Passive->GetBuffStatus(Entry)) { MergeStatus(Next, Entry); }
				}
			}
		}
		for (const auto Handle : ASC->GetActiveEffects(FGameplayEffectQuery()))
		{
			const auto* Active = ASC->GetActiveGameplayEffect(Handle);
			if (!Active || Active->bIsInhibited || !Active->Spec.Def || !Active->Spec.Def->IsA<UNFGE_Bleed>()) { continue; }
			FNF_BuffStatusEntry Entry;
			Entry.EffectTag = NFTag_Skill::UI_Status_Bleed;
			Entry.bActive = true;
			Entry.bIsDebuff = true;
			Entry.StackCount = Active->Spec.GetStackCount();
			Entry.MaxStackCount = FMath::Clamp(FMath::RoundToInt(Active->Spec.GetSetByCallerMagnitude(
				NFTag_Skill::Data_Bleed_MaxStacks, false, 5.f)), 1, 100);
			Entry.Duration = Active->Spec.GetDuration();
			Entry.EndServerTime = Active->GetEndTime();
			if (Entry.EndServerTime > Now) { MergeStatus(Next, Entry); }
		}
		for (const FNF_TagStatusSource& Source : GetTagStatusSources())
		{
			FNF_BuffStatusEntry Entry;
			if (MakeTagStatus(*ASC, Source, Now, Entry)) { MergeStatus(Next, Entry); }
		}
	}
	Next.Sort([](const auto& A, const auto& B) { return A.EffectTag.GetTagName().LexicalLess(B.EffectTag.GetTagName()); });
	if (Next == Statuses) { return; }
	Statuses = MoveTemp(Next);
	Owner->ForceNetUpdate();
	OnRep_Statuses();
}

void UNF_BuffStatusComponent::OnRep_Statuses()
{
	OnBuffStatusesChanged.Broadcast();
}

void UNF_BuffStatusComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UNF_BuffStatusComponent, Statuses, COND_OwnerOnly);
}
