#include "GamePlay/Combat/Components/NF_SkillHitFeedbackComponent.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameplayEffect.h"
#include "GamePlay/Combat/Components/NF_BeamTargetingComponent.h"
#include "GamePlay/Combat/Damage/NF_DamageLibrary.h"
#include "Player/Controller/NF_PlayerController.h"
#include "Player/State/NF_PlayerState.h"

namespace
{
	struct FSkillFeedbackWindow
	{
		double LastTime = 0.;
		double NextTime = 0.;
	};
	// 게임 스레드 전용. 컨트롤러별이라 PIE 월드/플레이어 사이에 제한을 공유하지 않는다.
	TMap<TWeakObjectPtr<ANF_PlayerController>, FSkillFeedbackWindow> FeedbackWindows;
}

UNF_SkillHitFeedbackComponent::UNF_SkillHitFeedbackComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FGameplayEffectSpecHandle UNF_SkillHitFeedbackComponent::MakeOwnedDamageSpec(AActor* Owner, const FGameplayEffectSpecHandle& Spec)
{
	if (!IsValid(Owner) || !Spec.IsValid() || !Spec.Data->GetContext().IsValid()) { return {}; }
	FGameplayEffectSpecHandle Copy(new FGameplayEffectSpec(*Spec.Data.Get()));
	auto Context = Spec.Data->GetContext().Duplicate();
	Context.AddSourceObject(Owner);
	Copy.Data->SetContext(Context, true);
	return Copy;
}

void UNF_SkillHitFeedbackComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		DamageResolvedHandle = UNF_DamageLibrary::OnDamageResolved().AddUObject(this, &ThisClass::HandleDamageResolved);
	}
}

void UNF_SkillHitFeedbackComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	UNF_DamageLibrary::OnDamageResolved().Remove(DamageResolvedHandle);
	DamageResolvedHandle.Reset();
	Super::EndPlay(Reason);
}

void UNF_SkillHitFeedbackComponent::HandleDamageResolved(AActor* Source, AActor* Target,
	float HealthDamage, float ShieldDamage, const FGameplayEffectSpec& Spec)
{
	TryNotifyHit(Source, Target, HealthDamage, ShieldDamage, Spec);
}

bool UNF_SkillHitFeedbackComponent::TryNotifyHit(AActor* Source, AActor* Target,
	float HealthDamage, float ShieldDamage, const FGameplayEffectSpec& Spec)
{
	if (!bEnableHitFeedback || !IsValid(GetOwner()) || !GetOwner()->HasAuthority() || !GetWorld()
		|| !IsValid(Source) || !IsValid(Target) || Source == Target
		|| Source->GetWorld() != GetWorld() || Target->GetWorld() != GetWorld()
		|| Spec.GetContext().GetSourceObject() != GetOwner()
		|| !FMath::IsFinite(HealthDamage) || !FMath::IsFinite(ShieldDamage)
		|| (HealthDamage <= 0.f && ShieldDamage <= 0.f)) { return false; }
	float Interval = HitFeedbackInterval;
	// 기존 레이저 BP에서 저장한 표시 여부/간격을 보존한다.
	if (const auto* Beam = GetOwner()->FindComponentByClass<UNF_BeamTargetingComponent>())
	{
		if (!Beam->IsHitFeedbackEnabled()) { return false; }
		Interval = Beam->GetHitFeedbackInterval();
	}
	const auto* SourcePawn = Cast<APawn>(Source);
	const auto* TargetPawn = Cast<APawn>(Target);
	const auto* SourceState = SourcePawn ? SourcePawn->GetPlayerState<ANF_PlayerState>() : nullptr;
	const auto* TargetState = TargetPawn ? TargetPawn->GetPlayerState<ANF_PlayerState>() : nullptr;
	auto* Controller = SourcePawn ? Cast<ANF_PlayerController>(SourcePawn->GetController()) : nullptr;
	if (!IsValid(Controller) || !IsValid(SourceState)) { return false; }
	// 플레이어 상태가 없는 몬스터/보스도 실제 피해가 발생했다면 표시한다.
	if (TargetState && (SourceState == TargetState || SourceState->NF_TeamID < 1 || TargetState->NF_TeamID < 1
		|| SourceState->NF_TeamID == TargetState->NF_TeamID)) { return false; }
	for (auto It = FeedbackWindows.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid()) { It.RemoveCurrent(); }
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const TWeakObjectPtr<ANF_PlayerController> Key(Controller);
	if (const auto* Window = FeedbackWindows.Find(Key))
	{
		if (Now >= Window->LastTime && Now < Window->NextTime) { return false; }
	}
	auto& Window = FeedbackWindows.FindOrAdd(Key);
	Window.LastTime = Now;
	Window.NextTime = Now + (FMath::IsFinite(Interval) ? FMath::Max(0.05f, Interval) : 0.15f);
	Controller->NotifyWeaponHitConfirmed();
	return true;
}
