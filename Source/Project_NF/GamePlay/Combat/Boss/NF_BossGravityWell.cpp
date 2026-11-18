#include "GamePlay/Combat/Boss/NF_BossGravityWell.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SceneComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/RootMotionSource.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "Net/UnrealNetwork.h"
#include "Player/Character/NF_Player.h"

ANF_BossGravityWell::ANF_BossGravityWell()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(30.0f);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	FalloffCurve = CreateDefaultSubobject<UCurveFloat>(TEXT("PullFalloff"));
}

ANF_BossGravityWell* ANF_BossGravityWell::SpawnWell(AActor* AuthorityActor, const FVector& InCenter,
	const float InRadius, const float InPullStrength, const float InDuration, const float InCenterDeadZoneRatio)
{
	if (!IsValid(AuthorityActor) || !AuthorityActor->HasAuthority() || !AuthorityActor->GetWorld()) return nullptr;
	UWorld* World = AuthorityActor->GetWorld();
	const FTransform Transform(FRotator::ZeroRotator, InCenter);
	ANF_BossGravityWell* Well = World->SpawnActorDeferred<ANF_BossGravityWell>(StaticClass(), Transform,
		AuthorityActor, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Well) return nullptr;
	Well->Center = InCenter;
	Well->Radius = FMath::Max(InRadius, 1.0f);
	Well->PullStrength = FMath::Max(InPullStrength, 0.0f);
	Well->Duration = FMath::Max(InDuration, 0.05f);
	Well->CenterDeadZoneRatio = FMath::Clamp(InCenterDeadZoneRatio, 0.0f, 0.9f);
	const AGameStateBase* State = World->GetGameState();
	Well->StartServerTime = State ? State->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
	Well->MotionName = FName(*FString::Printf(TEXT("NFBossGravityWell_%s"),
		*FGuid::NewGuid().ToString(EGuidFormats::Digits)));
	Well->bActive = true;
	Well->FinishSpawning(Transform);
	return Well;
}

void ANF_BossGravityWell::BeginPlay()
{
	Super::BeginPlay();
	RefreshTargets();
}

void ANF_BossGravityWell::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RefreshTargets();
}

void ANF_BossGravityWell::OnRep_Active()
{
	if (bActive) RefreshTargets();
	else RemoveAll();
}

float ANF_BossGravityWell::GetElapsed() const
{
	const UWorld* World = GetWorld();
	if (!World) return -1.0f;
	const AGameStateBase* State = World->GetGameState();
	if (!State) return HasAuthority() ? static_cast<float>(World->GetTimeSeconds() - StartServerTime) : -1.0f;
	return static_cast<float>(FMath::Max(0.0, State->GetServerWorldTimeSeconds() - StartServerTime));
}

bool ANF_BossGravityWell::ShouldAffect(const ACharacter* Character) const
{
	if (!IsValid(Character) || Character->IsActorBeingDestroyed()) return false;
	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (!Movement || !Movement->IsActive() || Movement->MovementMode == MOVE_None) return false;
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character);
	return !ASC || !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
}

void ANF_BossGravityWell::EnsureFalloffCurve()
{
	if (bFalloffBuilt || !FalloffCurve) return;
	bFalloffBuilt = true;
	// X = distance / Radius, Y = strength factor. Zero at the centre, full strength from the dead-zone edge outward.
	FRichCurve& Curve = FalloffCurve->FloatCurve;
	Curve.Reset();
	Curve.AddKey(0.0f, 0.0f);
	Curve.AddKey(FMath::Max(CenterDeadZoneRatio, KINDA_SMALL_NUMBER), 1.0f);
	Curve.AddKey(1.0f, 1.0f);
}

void ANF_BossGravityWell::RefreshTargets()
{
	UWorld* World = GetWorld();
	if (!World || !HasActorBegunPlay()) return;
	if (!bActive)
	{
		RemoveAll();
		return;
	}
	const float Elapsed = GetElapsed();
	if (Elapsed < 0.0f) return; // client: wait for the shared server clock instead of starting at t=0
	if (Elapsed >= Duration)
	{
		RemoveAll();
		return;
	}

	// Drop players that died / became invalid.
	for (int32 Index = Affected.Num() - 1; Index >= 0; --Index)
	{
		ACharacter* Character = Affected[Index].Get();
		if (!ShouldAffect(Character))
		{
			if (IsValid(Character)) RemoveFrom(Character);
			Affected.RemoveAtSwap(Index);
		}
	}

	const bool bServer = HasAuthority();
	for (TActorIterator<ANF_Player> It(World); It; ++It)
	{
		ANF_Player* Player = *It;
		// Server drives every player; a client only predicts its own locally controlled player.
		if (!bServer && !Player->IsLocallyControlled()) continue;
		if (!ShouldAffect(Player) || Affected.Contains(Player)) continue;
		ApplyTo(Player, Elapsed);
	}
}

void ANF_BossGravityWell::ApplyTo(ACharacter* Character, const float Elapsed)
{
	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (!Movement || MotionName.IsNone()) return;
	// A server correction may already have installed this named source on the client.
	if (!Movement->GetRootMotionSource(MotionName).IsValid())
	{
		EnsureFalloffCurve();
		const TSharedPtr<FRootMotionSource_RadialForce> Source = MakeShared<FRootMotionSource_RadialForce>();
		Source->InstanceName = MotionName;
		Source->AccumulateMode = ERootMotionAccumulateMode::Additive;
		Source->Priority = 500;
		Source->Location = FVector(Center);
		Source->LocationActor = nullptr;
		Source->Radius = Radius;
		Source->Strength = PullStrength;
		Source->bIsPush = false;
		Source->bNoZForce = true;
		Source->StrengthDistanceFalloff = CenterDeadZoneRatio > 0.0f ? FalloffCurve.Get() : nullptr;
		Source->StrengthOverTime = nullptr;
		Source->bUseFixedWorldDirection = false;
		Source->Duration = Duration;
		Source->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::MaintainLastRootMotionVelocity;
		Source->SetTime(FMath::Clamp(Elapsed, 0.0f, Duration));
		if (Movement->ApplyRootMotionSource(Source) == static_cast<uint16>(ERootMotionSourceID::Invalid)) return;
	}
	Affected.AddUnique(Character);
}

void ANF_BossGravityWell::RemoveFrom(ACharacter* Character) const
{
	if (!IsValid(Character) || MotionName.IsNone()) return;
	if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
	{
		if (Movement->GetRootMotionSource(MotionName).IsValid())
		{
			Movement->RemoveRootMotionSource(MotionName);
		}
	}
}

void ANF_BossGravityWell::RemoveAll()
{
	for (const TWeakObjectPtr<ACharacter>& Character : Affected)
	{
		RemoveFrom(Character.Get());
	}
	Affected.Reset();
	// A correction may have installed the source on a player this machine never tracked.
	if (UWorld* World = GetWorld(); World && !MotionName.IsNone())
	{
		for (TActorIterator<ANF_Player> It(World); It; ++It)
		{
			RemoveFrom(*It);
		}
	}
}

void ANF_BossGravityWell::StopWell()
{
	if (!HasAuthority() || !bActive) return;
	bActive = false;
	RemoveAll();
	ForceNetUpdate();
	SetActorTickEnabled(false);
	// Keep the actor briefly so clients receive bActive=false before destruction (EndPlay also cleans up).
	SetLifeSpan(0.5f);
}

void ANF_BossGravityWell::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bActive = false;
	RemoveAll();
	Super::EndPlay(EndPlayReason);
}

void ANF_BossGravityWell::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_BossGravityWell, bActive);
	DOREPLIFETIME_CONDITION(ANF_BossGravityWell, Center, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossGravityWell, Radius, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossGravityWell, PullStrength, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossGravityWell, Duration, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossGravityWell, CenterDeadZoneRatio, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossGravityWell, StartServerTime, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossGravityWell, MotionName, COND_InitialOnly);
}
