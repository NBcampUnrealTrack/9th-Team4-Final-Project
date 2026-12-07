#include "NF_GravityFieldComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/RootMotionSource.h"
#include "GamePlay/Skill/Execution/Targeting/NF_TargetQueryComponent.h"
#include "GamePlay/Skill/Execution/Targeting/NF_TacticalTargeting.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Common/GAS/Tags/NFTag_Monster.h"
#include "Net/UnrealNetwork.h"

namespace
{
	int32 GravityTeamID(const AActor* Actor)
	{
		const auto* Pawn = Cast<APawn>(Actor);

		const auto* State = Pawn ? Pawn->GetPlayerState<ANF_PlayerState>() : nullptr;

		return State && State->NF_TeamID > 0 ? State->NF_TeamID : INDEX_NONE;
	}
}

UNF_GravityFieldComponent::UNF_GravityFieldComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickInterval = .05f;
	TargetFilter.Team = ENF_TargetTeamFilter::Enemies;
	FalloffCurve = CreateDefaultSubobject<UCurveFloat>(TEXT("GravityPullFalloff"));
}

bool UNF_GravityFieldComponent::HasValidSettings() const
{
	return FMath::IsFinite(Radius) && Radius > 0.f && FMath::IsFinite(PullStrength) && PullStrength > 0.f
		&& FMath::IsFinite(Duration) && Duration >= .05f && FMath::IsFinite(CenterDeadZoneRatio)
		&& CenterDeadZoneRatio >= 0.f && CenterDeadZoneRatio <= .9f
		&& (TargetFilter.Team == ENF_TargetTeamFilter::All || TargetFilter.Team == ENF_TargetTeamFilter::Allies
			|| TargetFilter.Team == ENF_TargetTeamFilter::Enemies);
}

bool UNF_GravityFieldComponent::StartField(AActor* SourceAvatar)
{
	AActor* Owner = GetOwner();
	if (!IsValid(Owner) || !Owner->HasAuthority() || !Owner->GetIsReplicated() || !GetWorld()
		|| Frame.bStarted || !HasValidSettings() || !IsValid(SourceAvatar)
		|| SourceAvatar->GetWorld() != GetWorld() || Owner->GetActorLocation().ContainsNaN())
	{
		return false;
	}

	Source = SourceAvatar;

	SourceTeamID = GravityTeamID(SourceAvatar);

	Frame.bStarted = true;
	Frame.bActive = true;

	Frame.Center = Owner->GetActorLocation();

	const auto* State = GetWorld()->GetGameState();
	Frame.StartServerTime = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();

	Frame.MotionName = FName(*FString::Printf(TEXT("NFGravityField_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));

	Frame.Radius = Radius;
	Frame.Strength = PullStrength;
	Frame.Duration = Duration;
	Frame.DeadZoneRatio = CenterDeadZoneRatio;

	Frame.bHorizontalOnly = bHorizontalOnly;

	SetComponentTickEnabled(true);
	OnRep_Frame();
	if (Frame.bActive)
	{
		RefreshTargets();
	}

	Owner->ForceNetUpdate();

	return Frame.bActive;
}

void UNF_GravityFieldComponent::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Frame();
}

float UNF_GravityFieldComponent::GetElapsed() const
{
	if (!GetWorld())
	{
		return -1.f;
	}

	const auto* State = GetWorld()->GetGameState();
	if (!State && (!GetOwner() || !GetOwner()->HasAuthority()))
	{
		return -1.f;
	}

	const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();

	return static_cast<float>(FMath::Max(0.0, Now - Frame.StartServerTime));
}

bool UNF_GravityFieldComponent::CanAffect(ACharacter* Target) const
{
	if (!IsValid(Target) || Target->IsActorBeingDestroyed())
	{
		return false;
	}

	const auto* Movement = Target->GetCharacterMovement();
	if (!Movement || !Movement->IsActive() || Movement->MovementMode == MOVE_None)
	{
		return false;
	}

	const auto* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);

	return !ASC || (!ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death)
		&& !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead)
		&& !ASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_Dead));
}

bool UNF_GravityFieldComponent::PassesTeamFilter(ACharacter* Target) const
{
	if (TargetFilter.Team == ENF_TargetTeamFilter::All)
	{
		return true;
	}

	const int32 ResolvedTeam = Source.IsValid() ? GravityTeamID(Source.Get()) : INDEX_NONE;

	const int32 CurrentSourceTeam = ResolvedTeam > 0 ? ResolvedTeam : SourceTeamID;

	const int32 TargetTeam = GravityTeamID(Target);
	if (CurrentSourceTeam > 0 && TargetTeam > 0)
	{
		const bool bSame = CurrentSourceTeam == TargetTeam;

		return TargetFilter.Team == ENF_TargetTeamFilter::Allies ? bSame : !bSame;
	}

	if (TargetFilter.Team == ENF_TargetTeamFilter::Enemies)
	{
		if (Source.IsValid())
		{
			return NFIsTacticalEnemy(Source.Get(), Target);
		}

		return CurrentSourceTeam > 0 && Cast<ANF_Monster>(Target) != nullptr;
	}

	return Source.IsValid() && UNF_TargetQueryComponent::PassesFilter(Target, Source.Get(), TargetFilter);
}

void UNF_GravityFieldComponent::RefreshTargets()
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Frame.bActive)
	{
		return;
	}

	if (GetElapsed() >= Frame.Duration)
	{
		StopField();
		return;
	}

	FNF_TargetQuerySettings Query;
	Query.Shape.Shape = ENF_AreaDamageShape::Sphere;
	Query.Shape.Radius = Frame.Radius;

	Query.Filter = TargetFilter;
	Query.Filter.Team = ENF_TargetTeamFilter::All; // NF player team IDs are resolved explicitly below.

	Query.ObjectChannels = {ECC_Pawn}; Query.bRequireLineOfSight = bRequireLineOfSight;

	TArray<FNF_TargetQueryResult> Results;
	UNF_TargetQueryComponent::Query(GetWorld(), GetOwner(), Source.Get(), FTransform(Frame.Center), Query, FNF_AreaDamageTargetFilter(), Results);

	TArray<TObjectPtr<ACharacter>> Targets;
	for (const auto& Result : Results)
	{
		auto* Target = Cast<ACharacter>(Result.Target);
		if (CanAffect(Target) && PassesTeamFilter(Target))
		{
			Targets.AddUnique(Target);
		}
	}

	if (Frame.Targets != Targets)
	{
		Frame.Targets = MoveTemp(Targets);
		GetOwner()->ForceNetUpdate();
	}

	ReconcileMotion();
}

void UNF_GravityFieldComponent::ReconcileMotion()
{
	if (!Frame.bActive)
	{
		RemoveAll();
		return;
	}

	const float Elapsed = GetElapsed();
	if (Elapsed < 0.f)
	{
		return;
	}

	if (Elapsed >= Frame.Duration)
	{
		RemoveAll();
		return;
	}

	for (int32 Index = AppliedTargets.Num() - 1; Index >= 0; --Index)
	{
		auto* Target = AppliedTargets[Index].Get();
		if (!CanAffect(Target) || !Frame.Targets.Contains(Target))
		{
			RemoveFrom(Target);
			AppliedTargets.RemoveAtSwap(Index);
		}
	}

	const bool bAuthority = GetOwner() && GetOwner()->HasAuthority();
	// Also remove correction-installed sources that were never in our locally tracked list.
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		ACharacter* Target = *It;
		if ((bAuthority || Target->IsLocallyControlled()) && (!Frame.Targets.Contains(Target) || !CanAffect(Target)))
		{
			RemoveFrom(Target);
		}
	}

	for (ACharacter* Target : Frame.Targets)
	{
		if (CanAffect(Target) && (bAuthority || Target->IsLocallyControlled()))
		{
			ApplyTo(Target, Elapsed);
		}
	}
}

void UNF_GravityFieldComponent::ApplyTo(ACharacter* Target, float Elapsed)
{
	auto* Movement = Target->GetCharacterMovement();
	if (Frame.MotionName.IsNone())
	{
		return;
	}

	if (!Movement->GetRootMotionSource(Frame.MotionName).IsValid())
	{
		if (!bFalloffBuilt)
		{
			FalloffCurve->FloatCurve.Reset();
			FalloffCurve->FloatCurve.AddKey(0.f, 0.f);
			FalloffCurve->FloatCurve.AddKey(FMath::Max(Frame.DeadZoneRatio, KINDA_SMALL_NUMBER), 1.f);
			FalloffCurve->FloatCurve.AddKey(1.f, 1.f);
			bFalloffBuilt = true;
		}

		auto Motion = MakeShared<FRootMotionSource_RadialForce>();
		Motion->InstanceName = Frame.MotionName;
		Motion->AccumulateMode = ERootMotionAccumulateMode::Additive;
		Motion->Priority = 500;
		Motion->Location = Frame.Center;
		Motion->LocationActor = nullptr;

		Motion->Radius = Frame.Radius;
		Motion->Strength = Frame.Strength;

		Motion->bIsPush = false;
		Motion->bNoZForce = Frame.bHorizontalOnly;
		Motion->StrengthDistanceFalloff = Frame.DeadZoneRatio > 0.f ? FalloffCurve.Get() : nullptr;
		Motion->bUseFixedWorldDirection = false;
		Motion->Duration = Frame.Duration;
		Motion->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
		Motion->FinishVelocityParams.ClampVelocity = FMath::Max(0.f, Movement->GetMaxSpeed());
		Motion->SetTime(Elapsed);
		if (Movement->ApplyRootMotionSource(Motion) == static_cast<uint16>(ERootMotionSourceID::Invalid))
		{
			return;
		}
	}

	AppliedTargets.AddUnique(Target);
}

void UNF_GravityFieldComponent::RemoveFrom(ACharacter* Target) const
{
	if (!IsValid(Target) || Frame.MotionName.IsNone())
	{
		return;
	}

	if (auto* Movement = Target->GetCharacterMovement(); Movement && Movement->GetRootMotionSource(Frame.MotionName).IsValid())
	{
		Movement->RemoveRootMotionSource(Frame.MotionName);
	}
}

void UNF_GravityFieldComponent::RemoveAll()
{
	for (const auto& Target : AppliedTargets)
	{
		RemoveFrom(Target.Get());
	}

	AppliedTargets.Reset();
	// Corrections may install this source before our local target list resolves.
	if (GetWorld() && !Frame.MotionName.IsNone())
	{
		for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
		{
			RemoveFrom(*It);
		}
	}
}

void UNF_GravityFieldComponent::OnRep_Frame()
{
	if (!HasBegunPlay())
	{
		return;
	}

	SetComponentTickEnabled(Frame.bActive);
	if (Frame.bActive && !bLocalStarted)
	{
		bLocalStarted = true;
		OnFieldStarted.Broadcast();
	}

	if (!Frame.bActive && Frame.bStarted && !bLocalStopped)
	{
		bLocalStopped = true;
		RemoveAll();
		OnFieldStopped.Broadcast();
	}

	ReconcileMotion();
}

void UNF_GravityFieldComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		RefreshTargets();
	}
	else
	{
		ReconcileMotion();
	}
}

void UNF_GravityFieldComponent::StopField()
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Frame.bActive)
	{
		return;
	}

	Frame.bActive = false;
	Frame.Targets.Reset();
	RemoveAll();
	OnRep_Frame();
	GetOwner()->ForceNetUpdate();
}

void UNF_GravityFieldComponent::Deactivate()
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		StopField();
	}
	else
	{
		RemoveAll();
	}

	Super::Deactivate();
}

void UNF_GravityFieldComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	Frame.bActive = false;
	RemoveAll();
	if (bLocalStarted && !bLocalStopped)
	{
		bLocalStopped = true;
		OnFieldStopped.Broadcast();
	}

	Super::EndPlay(Reason);
}

void UNF_GravityFieldComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UNF_GravityFieldComponent, Frame);
}
