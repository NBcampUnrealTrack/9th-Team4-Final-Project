#include "NF_SkillExecutionActor.h"
#include "GamePlay/Skill/Preview/NF_SkillViewPoint.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GamePlay/Skill/Execution/Effects/NF_AreaDamageComponent.h"
#include "GamePlay/Skill/Presentation/NF_SkillHitFeedbackComponent.h"
#include "GamePlay/Skill/Preview/NF_AreaIndicatorComponent.h"
#include "GamePlay/Skill/Execution/Targeting/NF_BeamTargetingComponent.h"
#include "GamePlay/Skill/Execution/Targeting/NF_GroundTargetingComponent.h"
#include "GamePlay/Skill/Execution/Deployment/NF_DeployableHealthComponent.h"
#include "GamePlay/Skill/Execution/Projectiles/NF_ProjectileLaunchComponent.h"
#include "GamePlay/Skill/Execution/Projectiles/NF_GroundTravelComponent.h"
#include "GamePlay/Skill/Execution/Projectiles/NF_DetonationComponent.h"
#include "GamePlay/Skill/Execution/Effects/NF_ApplyEffectComponent.h"
#include "GamePlay/Skill/Execution/Targeting/NF_TargetQueryComponent.h"
#include "GamePlay/Skill/Execution/Effects/NF_HitEffectComponent.h"
#include "GamePlay/Skill/Execution/Deployment/NF_SpawnActorComponent.h"
#include "Components/SphereComponent.h"
#include "Components/ShapeComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GamePlay/Skill/NFGA_SkillBase.h"
#include "GamePlay/Skill/Active/NFGA_ActiveSkillBase.h"
#include "GameplayEffect.h"
#include "Net/UnrealNetwork.h"
#include "Project_NF.h"
#include "DrawDebugHelpers.h"
#include "NF_SkillComposition.h"
#include "Common/Data/HelperFunction/NF_DamageLibrary.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Player/Character/Component/NF_WeaponComponent.h"
#include "UpperBodyBlend/UpperBodyLayer.h"
#include "EngineUtils.h"
#include "Player/State/NF_PlayerState.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

ANF_SkillExecutionActor::ANF_SkillExecutionActor()
{
	bReplicates = true;
	SetReplicateMovement(true);
	PrimaryActorTick.bCanEverTick = true;
	SetNetUpdateFrequency(20.0f);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ExecutionRoot")));
	SkillHitFeedback = CreateDefaultSubobject<UNF_SkillHitFeedbackComponent>(TEXT("SkillHitFeedback"));
}

void ANF_SkillExecutionActor::PostInitializeComponents()
{
	if (auto* Deployment = FindComponentByClass<UNF_DeployableComponent>()) { Deployment->SetManagedStart(true); }
	if (auto* Launch = FindComponentByClass<UNF_ProjectileLaunchComponent>()) { Launch->ConfigureComponents(); }
	if (auto* Travel = FindComponentByClass<UNF_GroundTravelComponent>()) { Travel->ConfigureComponents(); }
	Super::PostInitializeComponents();
}

void ANF_SkillExecutionActor::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) { OnRep_Frame(); }
}

void ANF_SkillExecutionActor::InitializeExecution(AActor* Avatar, UNFGA_SkillBase* Ability)
{
	SourceAvatar = Avatar;
	SourceAbility = Ability;
	if (Ability)
	{
		if (const auto* ActiveSkill = Cast<UNFGA_ActiveSkillBase>(Ability)) { ActiveSkill->GetSkillPreviewData(Avatar, PreviewData); }
		const FNF_SkillTargetData* Target = FNF_SkillTargetData::Get(Ability->GetConfirmedTargetData());
		bGroundResolved = Target && Target->Kind == ENF_SkillTargetKind::GroundPoint;
		bHasLaunchDirection = Target && Target->Kind == ENF_SkillTargetKind::Direction;
		if (bHasLaunchDirection) { ConfirmedLaunchDirection = Target->AimDirection; }
	}
}

bool ANF_SkillExecutionActor::ValidateComposition() const
{
	TArray<UNF_BeamTargetingComponent*> Beams;
	TArray<UNF_GroundTargetingComponent*> Grounds;
	TArray<UNF_AreaDamageComponent*> Areas;
	TArray<UNF_RepeatApplicationComponent*> Repeats;
	TArray<UNF_DeployableComponent*> Deployments;
	TArray<UNF_DeployableHealthComponent*> Health;
	TArray<UNF_ProjectileLaunchComponent*> Launches;
	TArray<UNF_GroundTravelComponent*> Travels;
	TArray<UNF_DetonationComponent*> Detonations;
	TArray<UProjectileMovementComponent*> Movements;
	TArray<USphereComponent*> Spheres;
	TArray<UShapeComponent*> ProjectileShapes;
	TArray<UNF_ApplyEffectComponent*> ApplyEffects;
	TArray<UNF_TargetQueryComponent*> Queries;
	TArray<UNF_HitEffectComponent*> Hits;
	TArray<UNF_SpawnActorComponent*> Spawners;
	NF_GetCompositionComponents(this, Spawners);
	NF_GetCompositionComponents(this, ApplyEffects); NF_GetCompositionComponents(this, Queries); NF_GetCompositionComponents(this, Hits);
	NF_GetCompositionComponents(this, Launches); NF_GetCompositionComponents(this, Detonations);
	NF_GetCompositionComponents(this, Travels);
	NF_GetCompositionComponents(this, Movements); NF_GetCompositionComponents(this, Spheres);
	NF_GetCompositionComponents(this, ProjectileShapes);
	NF_GetCompositionComponents(this, Beams); NF_GetCompositionComponents(this, Grounds); NF_GetCompositionComponents(this, Areas);
	NF_GetCompositionComponents(this, Repeats); NF_GetCompositionComponents(this, Deployments); NF_GetCompositionComponents(this, Health);
	TArray<UAbilitySystemComponent*> AbilitySystems;
	NF_GetCompositionComponents(this, AbilitySystems);
	bool bValid = Beams.Num() + Grounds.Num() + Launches.Num() + Travels.Num() <= 1 && Areas.Num() <= 1 && Repeats.Num() <= 1
		&& Deployments.Num() <= 1 && Health.Num() <= 1 && (Repeats.IsEmpty() || !Areas.IsEmpty() || !Queries.IsEmpty()
			|| (ApplyEffects.Num() == 1 && ApplyEffects[0]->TargetMode == ENF_EffectTargetMode::Self))
		&& (Areas.IsEmpty() || !ApplyEffects.IsEmpty() || (DamageEffectClass && DamageMagnitudeTag.IsValid() && FMath::IsFinite(DamageMagnitude) && DamageMagnitude >= 0.0f))
		&& (Health.IsEmpty() || (AbilitySystems.Num() == 1 && !Deployments.IsEmpty()));
	// Spawn payloads are dispatched exactly once by the detonation path, never by repeat/hit callbacks.
	bValid &= Spawners.Num() <= 1 && (Spawners.IsEmpty() || (Detonations.Num() == 1
		&& Launches.Num() + Travels.Num() == 1 && Hits.IsEmpty()));
	for (auto* Spawner : Spawners) { bValid &= Spawner->HasValidSettings(); }
	for (auto* Beam : Beams) { bValid &= Beam->HasValidSettings(); }
	if (!Beams.IsEmpty() && Repeats.IsEmpty())
	{
		bValid &= FMath::IsFinite(InstantBeamVisualDuration) && InstantBeamVisualDuration >= 0.05f;
	}
	for (auto* Repeat : Repeats) { bValid &= Repeat->HasValidSettings(); }
	for (auto* Deployment : Deployments) { bValid &= Deployment->HasValidSettings(); }
	bValid &= Launches.Num() + Travels.Num() <= 1 && Detonations.Num() <= 1 && (Detonations.IsEmpty() || Launches.Num() + Travels.Num() == 1);
	if (!Travels.IsEmpty())
	{
		bValid &= Travels.Num() == 1 && Detonations.Num() == 1 && Spheres.Num() == 1 && Movements.IsEmpty()
			&& Repeats.IsEmpty() && Deployments.IsEmpty() && Hits.IsEmpty() && !bFollowSource;
		for (auto* Travel : Travels) { bValid &= Travel->HasValidSettings(); }
		for (auto* Detonation : Detonations) { bValid &= Detonation->HasValidSettings(); }
		for (auto* Sphere : Spheres) { bValid &= FMath::IsFinite(Sphere->GetScaledSphereRadius()) && Sphere->GetScaledSphereRadius() > 0; }
	}
	bValid &= ApplyEffects.Num() <= 1 && Queries.Num() <= 1 && Hits.Num() <= 1 && (Queries.IsEmpty() || Areas.IsEmpty());
	for (auto* Query : Queries) { bValid &= Query->HasValidSettings(); }
	for (auto* Apply : ApplyEffects)
	{
		bValid &= Apply->HasValidSettings();
		if (Apply->TargetMode == ENF_EffectTargetMode::Self) { bValid &= Areas.IsEmpty() && Queries.IsEmpty() && Hits.IsEmpty() && Launches.IsEmpty() && Travels.IsEmpty(); }
		else if (Apply->TargetMode == ENF_EffectTargetMode::Query) { bValid &= (!Queries.IsEmpty() || !Areas.IsEmpty()) && Hits.IsEmpty(); }
		else if (Apply->TargetMode == ENF_EffectTargetMode::Hit) { bValid &= Hits.Num() == 1 && Queries.IsEmpty() && Areas.IsEmpty() && Repeats.IsEmpty() && Beams.IsEmpty(); }
		else { bValid = false; }
	}
	if (!Hits.IsEmpty())
	{
		TArray<UPrimitiveComponent*> Primitives;
		NF_GetCompositionComponents(this, Primitives);
		bValid &= ApplyEffects.Num() == 1 && ApplyEffects[0]->TargetMode == ENF_EffectTargetMode::Hit && !Primitives.IsEmpty();
		for (auto* Hit : Hits) { bValid &= Hit->HasValidSettings(); }
	}
	if (!Launches.IsEmpty())
	{
		bValid &= Movements.Num() == 1 && ProjectileShapes.Num() == 1 && Repeats.IsEmpty() && Deployments.IsEmpty() && !bFollowSource;
		bValid &= Detonations.Num() == 1 || Hits.Num() == 1;
		for (auto* Launch : Launches) { bValid &= Launch->HasValidSettings(); }
		for (auto* Detonation : Detonations) { bValid &= Detonation->HasValidSettings(); }
		for (auto* Movement : Movements) { bValid &= FMath::IsFinite(Movement->ProjectileGravityScale) && Movement->ProjectileGravityScale >= 0.0f
			&& FMath::IsFinite(Movement->MaxSpeed) && Movement->MaxSpeed >= 0.0f; }
		for (auto* Shape : ProjectileShapes)
		{
			const float Radius = UNF_ProjectileLaunchComponent::GetCollisionRadius(Shape, HasAnyFlags(RF_ClassDefaultObject));
			bValid &= FMath::IsFinite(Radius) && Radius > 0.f;
		}
	}
	if (Beams.IsEmpty()) { for (auto* Area : Areas) { bValid &= Area->HasValidSettings(); } }
	if (HasActorBegunPlay()) { for (auto* Component : Health) { bValid &= Component->GetHealth() > 0.0f; } }
	if (!bValid) { UE_LOG(LogProject_NF, Warning, TEXT("[SkillExecution] Invalid composition %s: check duplicates, effect settings and health/ASC. Projectile: Launch + (Detonation or HitEffect) + one Shape collision (Sphere/Box/Capsule) + ProjectileMovement. SpawnActor requires Detonation and a valid replicated payload class, without HitEffect. Ground travel: GroundTravel + Detonation + Sphere, without Launch/ProjectileMovement/Repeat/Deployable/FollowSource."), *GetName()); }
	return bValid;
}

bool ANF_SkillExecutionActor::CanRunIndependently() const
{
	const auto* Repeat = FindComponentByClass<UNF_RepeatApplicationComponent>();
	return !Repeat || Repeat->HasFiniteLifetime() || FindComponentByClass<UNF_DeployableComponent>();
}

bool ANF_SkillExecutionActor::SurvivesCasterEMP() const
{
	return Frame.bActive && CanRunIndependently()
		&& (HasProjectileLaunch() || HasGroundTravel() || (FindComponentByClass<UNF_DeployableComponent>()
			&& !bFollowSource && !FindComponentByClass<UNF_BeamTargetingComponent>()));
}

bool ANF_SkillExecutionActor::PrepareExecution()
{
	if (!HasAuthority() || bStopping || !IsValid(SourceAvatar) || !SourceAbility.IsValid() || !ValidateComposition()) { return false; }
	if (auto* Launch = FindComponentByClass<UNF_ProjectileLaunchComponent>())
	{
		if (!bHasLaunchDirection || !Launch->PrepareLaunch(SourceAvatar, ConfirmedLaunchDirection)) { return false; }
	}
	if (auto* Travel = FindComponentByClass<UNF_GroundTravelComponent>())
	{
		if (!bHasLaunchDirection || !Travel->PrepareTravel(SourceAvatar, ConfirmedLaunchDirection)) { return false; }
	}
	if (!UpdateTarget()) { return false; }
	if (auto* Apply = FindComponentByClass<UNF_ApplyEffectComponent>())
	{
		if (!Apply->PrepareEffects(SourceAvatar, SourceAbility->GetAbilityLevel())) { return false; }
	}
	else if (FindComponentByClass<UNF_AreaDamageComponent>())
	{
		UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(SourceAvatar);
		if (!ASC) { return false; }
		FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
		Context.AddSourceObject(this);
		DamageSpec = ASC->MakeOutgoingSpec(DamageEffectClass, SourceAbility->GetAbilityLevel(), Context);
		if (!DamageSpec.IsValid()) { return false; }
		DamageSpec.Data->SetSetByCallerMagnitude(DamageMagnitudeTag, DamageMagnitude);
	}
	bPrepared = true;
	return true;
}

bool ANF_SkillExecutionActor::StartCosmeticExecution(AActor* Avatar, float Duration, float Radius, bool bShowRadius)
{
	if (!HasAuthority() || Frame.bActive || bStopping || !IsValid(Avatar)
		|| !FMath::IsFinite(Duration) || Duration <= 0.0f || !FMath::IsFinite(Radius) || Radius <= 0.0f) { return false; }
	SourceAvatar = Avatar;
	Frame.bCosmeticOnly = true;
	Frame.bActive = true;
	Frame.bHasTarget = true;
	Frame.Start = GetActorLocation();
	Frame.End = Frame.Start;
	Frame.DisplayRadius = Radius;
	Frame.bShowCosmeticRadius = bShowRadius;
	Frame.CosmeticDuration = Duration;
	// GA의 즉시 종료와 독립적으로 유지하고 복제 및 Timeline 완료에 여유를 둔다.
	SetLifeSpan(Duration + 0.5f);
	ForceNetUpdate();
	NotifyCosmeticStarted();
	return !IsActorBeingDestroyed();
}

void ANF_SkillExecutionActor::NotifyCosmeticStarted()
{
	if (bStartedNotified || GetNetMode() == NM_DedicatedServer) { return; }
	bStartedNotified = true;
	if (Frame.bShowCosmeticRadius)
	{
		DrawDebugSphere(GetWorld(), Frame.Start, Frame.DisplayRadius, 48, FColor::Cyan, false, Frame.CosmeticDuration, 0, 2.0f);
	}
	ExecutionStarted();
}

bool ANF_SkillExecutionActor::StartExecution()
{
	if (!HasAuthority() || bStopping || Frame.bActive || (!bPrepared && !PrepareExecution())) { return false; }
	const bool bSingleShotBeam = FindComponentByClass<UNF_BeamTargetingComponent>()
		&& !FindComponentByClass<UNF_RepeatApplicationComponent>() && SourceAbility.IsValid()
		&& SourceAbility->GetSkillExecutionMode() == ENF_SkillExecutionMode::Instant;
	if (bSingleShotBeam && (!FMath::IsFinite(InstantBeamVisualDuration) || InstantBeamVisualDuration < 0.05f)) { return false; }
	if (bFaceViewWhileBeamActive || FindComponentByClass<UNF_BeamTargetingComponent>())
	{
		SetActorTickEnabled(true);
		UE_LOG(LogProject_NF, Warning, TEXT("[BeamFacing] Start Execution=%s Beam=%s Source=%s Tick=%d"),
			*GetName(), *GetNameSafe(FindComponentByClass<UNF_BeamTargetingComponent>()), *GetNameSafe(SourceAvatar.Get()), IsActorTickEnabled());
	}
	if (auto* Deployment = FindComponentByClass<UNF_DeployableComponent>())
	{
		// BP-added components only exist after FinishSpawning. Use the actual casting ASC.
		Deployment->SetCasterAbilitySystem(SourceAbility.IsValid() ? SourceAbility->GetAbilitySystemComponentFromActorInfo() : nullptr);
		Deployment->OnDeploymentEnded.AddDynamic(this, &ANF_SkillExecutionActor::HandleDeploymentEnded);
		if (!Deployment->IsDeploymentActive() && !Deployment->StartDeployment()) { return false; }
	}
	Frame.bActive = true;
	UpdateLocalBeamAim();
	const auto* Area = FindComponentByClass<UNF_AreaDamageComponent>();
	const auto* Query = FindComponentByClass<UNF_TargetQueryComponent>();
	Frame.DisplayRadius = Area ? Area->GetDefaultShape().Radius : (Query ? Query->Settings.Shape.Radius : PreviewData.DisplayRadius);
	UpdateBeamSourceFacing();
	UpdateTarget();
	Frame.bSingleShotBeam = bSingleShotBeam;
	if (bSingleShotBeam)
	{
		// 원격 플레이어의 첫 카메라 RPC를 기다리는 동안 피해를 확정하지 않는다.
		if (!Frame.bHasTarget)
		{
			GetWorld()->GetTimerManager().SetTimer(InstantBeamTimer, this, &ThisClass::FinishInstantBeam, 0.5f, false);
			ForceNetUpdate();
			return true;
		}
		return FireInstantBeam();
	}
	bStartedNotified = true;
	ExecutionStarted();
	if (!Frame.bActive || IsActorBeingDestroyed()) { return false; }
	if (auto* Hit = FindComponentByClass<UNF_HitEffectComponent>())
	{
		Hit->OnHitEffectsSubmitted.AddDynamic(this, &ANF_SkillExecutionActor::HandleHitEffectsSubmitted);
		if (!Hit->StartListening(SourceAvatar)) { StopExecution(); return false; }
	}
	if (auto* Launch = FindComponentByClass<UNF_ProjectileLaunchComponent>())
	{
		auto* Detonation = FindComponentByClass<UNF_DetonationComponent>();
		if (Detonation)
		{
			Detonation->OnDetonated.AddDynamic(this, &ANF_SkillExecutionActor::HandleDetonated);
			if (!Detonation->Arm(Cast<UPrimitiveComponent>(GetRootComponent()))) { StopExecution(); return false; }
		}
		if (!Launch->Launch(SourceAvatar)) { StopExecution(); return false; }
		// 명중 전용 투사체가 빗나가도 무한히 남지 않는다.
		if (!Detonation) { SetLifeSpan(10.0f); }
	}
	else if (auto* Travel = FindComponentByClass<UNF_GroundTravelComponent>())
	{
		auto* Detonation = FindComponentByClass<UNF_DetonationComponent>();
		Travel->OnTravelEnded.AddDynamic(this, &ThisClass::HandleGroundTravelEnded);
		Detonation->OnDetonated.AddDynamic(this, &ThisClass::HandleDetonated);
		if (!Detonation->Arm(Cast<UPrimitiveComponent>(GetRootComponent()), false) || !Travel->StartTravel())
		{
			StopExecution(); return false;
		}
	}
	else if (auto* Repeat = FindComponentByClass<UNF_RepeatApplicationComponent>())
	{
		Repeat->OnApplication.AddDynamic(this, &ANF_SkillExecutionActor::ApplyAttack);
		Repeat->OnRepeatStopped.AddDynamic(this, &ANF_SkillExecutionActor::HandleRepeatStopped);
		if (!Repeat->StartRepeating()) { StopExecution(); return false; }
	}
	else if (FindComponentByClass<UNF_AreaDamageComponent>() || FindComponentByClass<UNF_TargetQueryComponent>()
		|| FindComponentByClass<UNF_ApplyEffectComponent>()) { ApplyAttack(1); }
	// 일회성 실행은 설치물/반복 수명이 없으면 짧게 표시한 뒤 제거한다.
	if (!FindComponentByClass<UNF_DeployableComponent>() && !FindComponentByClass<UNF_RepeatApplicationComponent>()
		&& !FindComponentByClass<UNF_DetonationComponent>()
		&& !FindComponentByClass<UNF_HitEffectComponent>()
		&& SourceAbility.IsValid() && SourceAbility->GetSkillExecutionMode() == ENF_SkillExecutionMode::Instant)
	{
		SetLifeSpan(0.5f);
	}
	ForceNetUpdate();
	UpdateVisuals();
	return true;
}

bool ANF_SkillExecutionActor::UpdateTarget()
{
	if (Frame.bBeamAimLocked) { return Frame.bHasTarget; }
	Frame.bBeamSurfaceHit = false;
	Frame.BeamHitActor = nullptr;
	Frame.BeamHitComponent = nullptr;
	Frame.BeamImpactBone = NAME_None;
	Frame.BeamImpactNormal = FVector::ZeroVector;
	if (FindComponentByClass<UNF_ProjectileLaunchComponent>() || FindComponentByClass<UNF_GroundTravelComponent>())
	{
		Frame.Start = GetActorLocation(); Frame.End = Frame.Start; Frame.bHasTarget = true; return true;
	}
	if (!IsValid(SourceAvatar)) { Frame.bHasTarget = false; return false; }
	if (auto* Beam = FindComponentByClass<UNF_BeamTargetingComponent>())
	{
		FHitResult BeamHit;
		const auto* Pawn = Cast<APawn>(SourceAvatar.Get());
		if (Frame.bActive && Pawn && Pawn->IsPlayerControlled())
		{
			// 클라이언트 조준 정보가 없거나 끊기면 눈 기준으로 임의 피해를 주지 않는다.
			const bool bFresh = bHasBeamAim && GetWorld() && LastBeamAimReceiveTime >= 0.
				&& GetWorld()->GetTimeSeconds() - LastBeamAimReceiveTime <= 0.5
				&& BeamAimController.Get() == Pawn->GetController();
			if (!bFresh || !Beam->ValidateAimView(SourceAvatar, BeamViewLocation, BeamViewDirection))
			{
				Frame.bHasTarget = false;
				return false;
			}
			Frame.bHasTarget = Beam->CalculateBeamFromView(SourceAvatar, BeamViewLocation, BeamViewDirection, Frame.Start, Frame.End, &BeamHit);
		}
		else { Frame.bHasTarget = Beam->CalculateBeam(SourceAvatar, Frame.Start, Frame.End, &BeamHit); }
		// 표시 전용 충돌 정보. 데칼은 각 클라이언트에서 생성한다.
		if (Frame.bHasTarget && BeamHit.bBlockingHit && !BeamHit.bStartPenetrating)
		{
			Frame.BeamHitActor = BeamHit.GetActor();
			Frame.BeamHitComponent = BeamHit.GetComponent();
			Frame.BeamImpactBone = BeamHit.BoneName;
			Frame.BeamImpactNormal = BeamHit.ImpactNormal;
		}
		const UPrimitiveComponent* HitComponent = BeamHit.GetComponent();
		Frame.bBeamSurfaceHit = Frame.bHasTarget && BeamHit.bBlockingHit && !BeamHit.bStartPenetrating
			&& IsValid(HitComponent);
		if (Frame.bBeamSurfaceHit)
		{
			Frame.BeamImpactNormal = BeamHit.ImpactNormal;
			Frame.BeamHitActor = BeamHit.GetActor();
		}
	}
	else
	{
		if (auto* Ground = FindComponentByClass<UNF_GroundTargetingComponent>())
		{
			if (!bGroundResolved || bFollowSource)
			{
				FHitResult Hit;
				FVector Direction;
				if (!Ground->FindGroundTarget(SourceAvatar, PreviewData.TargetRange, PreviewData.GroundSearchDepth, Hit, Direction))
				{
					Frame.bHasTarget = false; return false;
				}
				SetActorLocationAndRotation(Hit.ImpactPoint, Direction.Rotation());
				bGroundResolved = true;
			}
		}
		else if (bFollowSource) { SetActorTransform(SourceAvatar->GetActorTransform()); }
		Frame.Start = GetActorLocation();
		Frame.End = Frame.Start;
		Frame.bHasTarget = true;
	}
	return Frame.bHasTarget;
}

bool ANF_SkillExecutionActor::FireInstantBeam()
{
	if (!HasAuthority() || bStopping || !Frame.bActive || !Frame.bHasTarget || Frame.bBeamAimLocked) { return false; }
	Frame.bBeamAimLocked = true;
	ClearBeamFacingPrerequisite();
	ReleaseBeamAimPose();
	bStartedNotified = true;
	ExecutionStarted();
	if (!Frame.bActive || bStopping || IsActorBeingDestroyed()) { return false; }
	ApplyAttack(1);
	if (!Frame.bActive || bStopping || IsActorBeingDestroyed()) { return false; }
	GetWorld()->GetTimerManager().SetTimer(InstantBeamTimer, this, &ThisClass::FinishInstantBeam, InstantBeamVisualDuration, false);
	ForceNetUpdate();
	UpdateVisuals();
	return true;
}

void ANF_SkillExecutionActor::ApplyAttack(int32 Index)
{
	if (!HasAuthority() || !Frame.bActive || Frame.bCosmeticOnly || bStopping || !UpdateTarget()) { return; }
	if (Frame.bBeamAimLocked)
	{
		if (bSingleShotDamageApplied) { return; }
		bSingleShotDamageApplied = true;
	}
	auto* Apply = FindComponentByClass<UNF_ApplyEffectComponent>();
	auto* Query = FindComponentByClass<UNF_TargetQueryComponent>();
	auto* Area = FindComponentByClass<UNF_AreaDamageComponent>();
	if (Apply && Apply->TargetMode == ENF_EffectTargetMode::Hit) { return; }
	if (Apply && Apply->TargetMode == ENF_EffectTargetMode::Self) { Apply->ApplyToSelf(); return; }
	if (!Query && !Area) { return; }
	FTransform Transform = GetActorTransform();
	FNF_AreaDamageShape Shape = Query ? Query->Settings.Shape : Area->GetDefaultShape();
	if (auto* Beam = FindComponentByClass<UNF_BeamTargetingComponent>())
	{
		const FVector DamageEnd = Frame.End + (Frame.End - Frame.Start).GetSafeNormal();
		const FVector Delta = DamageEnd - Frame.Start;
		Shape.Shape = ENF_AreaDamageShape::Box;
		Shape.BoxHalfExtent = FVector(Delta.Size() * 0.5f, Beam->GetHalfWidth(), Beam->GetHalfWidth());
		Transform = FTransform(Delta.Rotation(), (Frame.Start + DamageEnd) * 0.5f);
	}
	const FNF_AreaDamageTargetFilter Filter;
	// Beam attacks must not submit effects to teammates. Other compositions may intentionally buff allies.
	const bool bBeamAttack = FindComponentByClass<UNF_BeamTargetingComponent>() != nullptr;
	const auto IsBeamTeammate = [this, bBeamAttack](const FNF_TargetQueryResult& Result)
	{
		if (!bBeamAttack) { return false; }
		const APawn* SourcePawn = Cast<APawn>(SourceAvatar);
		const APawn* TargetPawn = Cast<APawn>(Result.Target.Get());
		const auto* SourceState = SourcePawn ? SourcePawn->GetPlayerState<ANF_PlayerState>() : nullptr;
		const auto* TargetState = TargetPawn ? TargetPawn->GetPlayerState<ANF_PlayerState>() : nullptr;
		return SourceState && TargetState && SourceState->NF_TeamID >= 1
			&& SourceState->NF_TeamID == TargetState->NF_TeamID;
	};
	if (Apply || Query)
	{
		TArray<FNF_TargetQueryResult> Targets;
		if (Query) { Query->FindTargetsWithShape(Transform, Shape, SourceAvatar, Targets); }
		else { Area->FindAreaTargets(Transform, Shape, SourceAvatar, Filter, Targets); }
		Targets.RemoveAll(IsBeamTeammate);
		// 탐색 이벤트에서 스킬을 종료한 경우 후속 GE를 적용하지 않는다.
		if (Frame.bActive && !bStopping && Apply) { Apply->ApplyToTargets(Targets, Transform.GetLocation()); }
	}
	else if (bBeamAttack)
	{
		TArray<FNF_TargetQueryResult> Targets;
		Area->FindAreaTargets(Transform, Shape, SourceAvatar, Filter, Targets);
		Targets.RemoveAll(IsBeamTeammate);
		for (const FNF_TargetQueryResult& Target : Targets)
		{
			if (!Frame.bActive || bStopping) { break; }
			UNF_DamageLibrary::SubmitDamageSpec(this, Target.Target, DamageSpec, Transform.GetLocation(), Target.Hit);
		}
	}
	else { Area->SubmitAreaDamage(Transform, Shape, DamageSpec, SourceAvatar, Filter); }
}

void ANF_SkillExecutionActor::UpdateLocalBeamAim()
{
	const auto* Pawn = Cast<APawn>(SourceAvatar.Get());
	auto* Controller = IsValid(Pawn) && Pawn->IsLocallyControlled() ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!Frame.bActive || Frame.bBeamAimLocked || Frame.bCosmeticOnly || bStopping || !GetWorld() || !IsValid(Controller)
		|| Controller->GetPawn() != Pawn || Controller->GetViewTarget() != Pawn || GetOwner() != Pawn
		|| !FindComponentByClass<UNF_BeamTargetingComponent>()) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextBeamAimSendTime) { return; }
	NextBeamAimSendTime = Now + 0.05;
	FVector Location;
	FRotator Rotation;
	// 카메라 컴포넌트가 아닌 실제 로컬 화면의 최종 시점을 사용한다.
	Controller->GetPlayerViewPoint(Location, Rotation);
	if (Location.ContainsNaN() || Rotation.ContainsNaN()) { return; }
	if (HasAuthority()) { AcceptBeamAim(Location, Rotation.Vector()); }
	else { ServerUpdateBeamAim(Location, Rotation.Vector()); }
}

bool ANF_SkillExecutionActor::AcceptBeamAim(FVector ViewLocation, FVector ViewDirection)
{
	if (Frame.bBeamAimLocked) { return false; }
	const auto* Pawn = Cast<APawn>(SourceAvatar.Get());
	const auto* Controller = IsValid(Pawn) ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	const auto* Beam = FindComponentByClass<UNF_BeamTargetingComponent>();
	if (!HasAuthority() || !Frame.bActive || Frame.bCosmeticOnly || bStopping || !GetWorld()
		|| !IsValid(Controller) || Controller->GetPawn() != Pawn || GetOwner() != Pawn || !Beam) { return false; }
	const double Now = GetWorld()->GetTimeSeconds();
	// 20Hz 전송을 허용하고, 과도한 RPC/비정상 카메라 위치·방향은 버린다.
	if ((LastBeamAimReceiveTime >= 0. && Now - LastBeamAimReceiveTime < 0.025)
		|| !Beam->ValidateAimView(SourceAvatar, ViewLocation, ViewDirection)) { return false; }
	BeamViewLocation = ViewLocation;
	BeamViewDirection = ViewDirection.GetSafeNormal();
	BeamAimController = Pawn->GetController();
	LastBeamAimReceiveTime = Now;
	bHasBeamAim = true;
	return true;
}

void ANF_SkillExecutionActor::ServerUpdateBeamAim_Implementation(FVector_NetQuantize10 ViewLocation, FVector_NetQuantizeNormal ViewDirection)
{
	if (AcceptBeamAim(ViewLocation, ViewDirection))
	{
		UpdateTarget();
		if (Frame.bSingleShotBeam && Frame.bHasTarget) { FireInstantBeam(); }
		ForceNetUpdate();
	}
}

void ANF_SkillExecutionActor::ClearBeamFacingPrerequisite()
{
	if (FacingMovement.IsValid()) { RemoveTickPrerequisiteComponent(FacingMovement.Get()); }
	FacingMovement.Reset();
}

void ANF_SkillExecutionActor::ReleaseBeamAimPose()
{
	auto* Character = BeamAimCharacter.Get();
	BeamAimCharacter.Reset();
	if (!IsValid(Character) || !Character->IsLocallyControlled()) { return; }
	// Another maintained beam may still own the same local aim request.
	for (TActorIterator<ANF_SkillExecutionActor> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsActorBeingDestroyed() && It->Frame.bActive
			&& It->BeamAimCharacter.Get() == Character) { return; }
	}
	const auto* Weapon = Character->FindComponentByClass<UNF_WeaponComponent>();
	// Restore today's real weapon zoom state, not a stale value from skill start.
	// Fire-held/combat-hold requests remain owned by the existing upper-body layer.
	UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByZoom(Character, Weapon && Weapon->IsZooming());
}

void ANF_SkillExecutionActor::UpdateBeamSourceFacing()
{
	auto* Character = Cast<ACharacter>(SourceAvatar.Get());
	if (!Frame.bActive || Frame.bBeamAimLocked || Frame.bCosmeticOnly || !bFaceViewWhileBeamActive
		|| !FindComponentByClass<UNF_BeamTargetingComponent>() || !IsValid(Character)
		|| Character->IsActorBeingDestroyed() || !Character->GetController()
		|| (!Character->HasAuthority() && !Character->IsLocallyControlled()))
	{
		if (Frame.bActive && bFaceViewWhileBeamActive && !bFacingDiagnosticLogged)
		{
			bFacingDiagnosticLogged = true;
			UE_LOG(LogProject_NF, Warning, TEXT("[BeamFacing] Skipped Execution=%s Beam=%s Source=%s Character=%s Controller=%s Cosmetic=%d Local=%d Authority=%d"),
				*GetName(), *GetNameSafe(FindComponentByClass<UNF_BeamTargetingComponent>()), *GetNameSafe(SourceAvatar.Get()),
				*GetNameSafe(Character), *GetNameSafe(Character ? Character->GetController() : nullptr), Frame.bCosmeticOnly,
				Character && Character->IsLocallyControlled(), Character && Character->HasAuthority());
		}
		ClearBeamFacingPrerequisite();
		ReleaseBeamAimPose();
		return;
	}

	if (BeamAimCharacter.IsValid() && BeamAimCharacter.Get() != Character) { ReleaseBeamAimPose(); }
	if (Character->IsLocallyControlled())
	{
		BeamAimCharacter = Character;
		// The existing layer requests MotionMatching aim and sends it through predicted movement.
		// Maintain the pose even if a physical right-button release clears it during the beam.
		UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByZoom(Character, true);
	}
	else { ReleaseBeamAimPose(); }

	// Apply after normal movement rotation; never overwrite the player's aim/toggle input.
	auto* Movement = Character->GetCharacterMovement();
	if (FacingMovement.Get() != Movement)
	{
		ClearBeamFacingPrerequisite();
		if (Movement) { AddTickPrerequisiteComponent(Movement); FacingMovement = Movement; }
	}
	// Camera components may still contain last frame's transform before camera update.
	// Control rotation is also available on the authority for a remote player.
	const FRotator ViewRotation = Character->GetControlRotation();
	if (ViewRotation.ContainsNaN()) { return; }
	FRotator Facing = Character->GetActorRotation();
	const float PreviousYaw = Facing.Yaw;
	Facing.Yaw = ViewRotation.Yaw;
	Character->SetActorRotation(Facing);
	if (!bFacingDiagnosticLogged)
	{
		bFacingDiagnosticLogged = true;
		UE_LOG(LogProject_NF, Warning, TEXT("[BeamFacing] Applied Execution=%s Source=%s Local=%d Authority=%d Yaw=%.2f -> %.2f ViewYaw=%.2f"),
			*GetName(), *GetNameSafe(Character), Character->IsLocallyControlled(), Character->HasAuthority(),
			PreviousYaw, Character->GetActorRotation().Yaw, ViewRotation.Yaw);
	}
}

void ANF_SkillExecutionActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateLocalBeamAim();
	UpdateBeamSourceFacing();
	if (HasAuthority() && Frame.bActive && !Frame.bCosmeticOnly)
	{
		// 이미 발사된 투사체는 시전자 제거 이후에도 자신의 폭발 시점까지 유지한다.
		if (!FindComponentByClass<UNF_ProjectileLaunchComponent>() && !FindComponentByClass<UNF_GroundTravelComponent>()
			&& (!IsValid(SourceAvatar) || SourceAvatar->IsActorBeingDestroyed())) { StopExecution(); return; }
		if (!Frame.bBeamAimLocked) { UpdateTarget(); }
	}
	UpdateVisuals();
}

void ANF_SkillExecutionActor::FinishInstantBeam()
{
	StopExecution();
}

void ANF_SkillExecutionActor::UpdateVisuals()
{
	if (GetNetMode() == NM_DedicatedServer || Frame.bCosmeticOnly) { return; }
	if (auto* Beam = FindComponentByClass<UNF_BeamTargetingComponent>())
	{
		if (Frame.bActive && Frame.bHasTarget)
		{
			Beam->ShowBeam(Frame.Start, Frame.End);
			if (!Frame.bSingleShotBeam || !bSingleShotImpactShown)
			{
				Beam->UpdateImpactDecal(Frame.bBeamSurfaceHit, Frame.End, Frame.BeamImpactNormal,
					Frame.BeamHitComponent.Get(), Frame.BeamImpactBone, Frame.End - Frame.Start);
				bSingleShotImpactShown = Frame.bSingleShotBeam;
			}
		}
		else { Beam->HideBeam(); }
	}
	TArray<UNF_AreaIndicatorComponent*> Indicators;
	GetComponents(Indicators);
	for (auto* Area : Indicators)
	{
		if (Frame.bActive && Frame.bHasTarget) { Area->ShowArea(Frame.End, Frame.DisplayRadius, FVector::UpVector); }
		else { Area->HideArea(); }
	}
}

#if WITH_EDITOR
EDataValidationResult ANF_SkillExecutionActor::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult ParentResult = Super::IsDataValid(Context);
	if (!ValidateComposition())
	{
		Context.AddError(FText::FromString(TEXT("Invalid skill composition: check duplicates, ApplyEffect settings and health/ASC. Projectile: Launch + (Detonation or HitEffect) + one Shape collision (Sphere/Box/Capsule) + ProjectileMovement. SpawnActor requires Detonation and a valid replicated payload class, without HitEffect. Ground travel: GroundTravel + Detonation + Sphere, without Launch/ProjectileMovement/Repeat/Deployable/FollowSource.")));
		return EDataValidationResult::Invalid;
	}
	return ParentResult == EDataValidationResult::Invalid ? ParentResult : EDataValidationResult::Valid;
}
#endif

void ANF_SkillExecutionActor::StopExecution()
{
	if (!HasAuthority() || bStopping) { return; }
	GetWorldTimerManager().ClearTimer(InstantBeamTimer);
	bStopping = true;
	Frame.bActive = false;
	bHasBeamAim = false;
	BeamAimController.Reset();
	ClearBeamFacingPrerequisite();
	ReleaseBeamAimPose();
	if (Frame.bCosmeticOnly)
	{
		ForceNetUpdate();
		if (GetNetMode() != NM_DedicatedServer) { ExecutionStopped(); }
		if (!bEndedNotified) { bEndedNotified = true; OnExecutionEnded.Broadcast(); }
		if (!IsActorBeingDestroyed()) { SetLifeSpan(0.5f); }
		return;
	}
	if (auto* Hit = FindComponentByClass<UNF_HitEffectComponent>()) { Hit->StopListening(); }
	if (auto* Apply = FindComponentByClass<UNF_ApplyEffectComponent>()) { Apply->StopEffects(); }
	if (auto* Detonation = FindComponentByClass<UNF_DetonationComponent>()) { Detonation->Disarm(); }
	if (auto* Launch = FindComponentByClass<UNF_ProjectileLaunchComponent>()) { Launch->StopProjectile(); }
	if (auto* Travel = FindComponentByClass<UNF_GroundTravelComponent>()) { Travel->StopTravel(); }
	if (auto* Repeat = FindComponentByClass<UNF_RepeatApplicationComponent>()) { Repeat->StopRepeating(); }
	if (auto* Deployment = FindComponentByClass<UNF_DeployableComponent>()) { Deployment->EndDeployment(); }
	ForceNetUpdate();
	UpdateVisuals();
	ExecutionStopped();
	if (!bEndedNotified) { bEndedNotified = true; OnExecutionEnded.Broadcast(); }
	if (!IsActorBeingDestroyed() && !FindComponentByClass<UNF_DeployableComponent>()) { SetLifeSpan(0.5f); }
}

void ANF_SkillExecutionActor::HandleRepeatStopped(ENF_RepeatStopReason Reason) { StopExecution(); }
void ANF_SkillExecutionActor::HandleHitEffectsSubmitted(AActor* Target, int32 EffectCount)
{
	if (auto* Hit = FindComponentByClass<UNF_HitEffectComponent>())
	{
		if (Hit->bEndExecutionAfterHit && EffectCount > 0) { StopExecution(); }
	}
}
void ANF_SkillExecutionActor::HandleDeploymentEnded(ENF_DeploymentEndReason Reason) { StopExecution(); }
void ANF_SkillExecutionActor::OnRep_Frame()
{
	if (!HasActorBegunPlay()) { return; }
	if (Frame.bActive && (bFaceViewWhileBeamActive || FindComponentByClass<UNF_BeamTargetingComponent>())) { SetActorTickEnabled(true); }
	if (!Frame.bActive) { ReleaseBeamAimPose(); ClearBeamFacingPrerequisite(); }
	UpdateVisuals();
	if (Frame.bActive && !bStartedNotified && (!Frame.bSingleShotBeam || Frame.bBeamAimLocked))
	{
		if (Frame.bCosmeticOnly) { NotifyCosmeticStarted(); }
		else { bStartedNotified = true; ExecutionStarted(); }
	}
	if (!Frame.bActive && bStartedNotified && !bEndedNotified) { bEndedNotified = true; ExecutionStopped(); }
}
void ANF_SkillExecutionActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_SkillExecutionActor, SourceAvatar);
	DOREPLIFETIME(ANF_SkillExecutionActor, Frame);
}
void ANF_SkillExecutionActor::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearBeamFacingPrerequisite();
	ReleaseBeamAimPose();
	if (HasAuthority()) { StopExecution(); }
	else if (!bEndedNotified)
	{
		bEndedNotified = true;
		Frame.bActive = false;
		UpdateVisuals();
		ExecutionStopped();
	}
	Super::EndPlay(Reason);
}

bool ANF_SkillExecutionActor::HasProjectileLaunch() const
{
	TArray<UNF_ProjectileLaunchComponent*> Launches;
	NF_GetCompositionComponents(this, Launches);
	return !Launches.IsEmpty();
}

bool ANF_SkillExecutionActor::HasGroundTravel() const
{
	TArray<UNF_GroundTravelComponent*> Travels;
	NF_GetCompositionComponents(this, Travels);
	return !Travels.IsEmpty();
}

bool ANF_SkillExecutionActor::GetProjectilePreviewData(AActor* Avatar, FNF_SkillPreviewData& Data) const
{
	if (HasGroundTravel())
	{
		// Direction input is shared with thrown skills; a ballistic trajectory is not appropriate here.
		Data = PreviewData;
		Data.bHasProjectilePath = false;
		TArray<UNF_SpawnActorComponent*> Spawners;
		NF_GetCompositionComponents(this, Spawners);
		if (Spawners.Num() == 1) { Data.DisplayRadius = FMath::Max(Data.DisplayRadius, Spawners[0]->GetPayloadRadius()); }
		return IsValid(Avatar);
	}
	TArray<UNF_ProjectileLaunchComponent*> Launches;
	TArray<UNF_DetonationComponent*> Detonations;
	TArray<UProjectileMovementComponent*> Movements;
	TArray<UShapeComponent*> Shapes;
	TArray<UNF_AreaDamageComponent*> Areas;
	NF_GetCompositionComponents(this, Launches); NF_GetCompositionComponents(this, Detonations);
	NF_GetCompositionComponents(this, Movements); NF_GetCompositionComponents(this, Shapes); NF_GetCompositionComponents(this, Areas);
	TArray<UNF_TargetQueryComponent*> Queries;
	NF_GetCompositionComponents(this, Queries);
	TArray<UNF_HitEffectComponent*> Hits;
	NF_GetCompositionComponents(this, Hits);
	if (!IsValid(Avatar) || !Avatar->GetWorld() || Launches.Num() != 1 || Detonations.Num() > 1
		|| (Detonations.IsEmpty() && Hits.Num() != 1) || Movements.Num() != 1 || Shapes.Num() != 1) { return false; }
	FVector Eyes;
	FRotator Rotation;
	NFGetSkillViewPoint(Avatar, Eyes, Rotation);
	Data = FNF_SkillPreviewData();
	Data.ProjectileRadius = UNF_ProjectileLaunchComponent::GetCollisionRadius(Shapes[0], HasAnyFlags(RF_ClassDefaultObject));
	if ((!Detonations.IsEmpty() && !Detonations[0]->HasValidSettings()) || !Launches[0]->CalculateLaunch(Avatar, Rotation.Vector(), Data.ProjectileRadius, Movements[0]->MaxSpeed,
		Data.LaunchLocation, Data.LaunchVelocity)) { return false; }
	Data.bHasProjectilePath = true;
	Data.FlightTime = Detonations.IsEmpty() ? 10.0f : Detonations[0]->GetPreviewTime();
	Data.GravityZ = Avatar->GetWorld()->GetGravityZ() * Movements[0]->ProjectileGravityScale;
	Data.DisplayRadius = Areas.Num() == 1 ? Areas[0]->GetDefaultShape().Radius : (Queries.Num() == 1 ? Queries[0]->Settings.Shape.Radius : 0.0f);
	TArray<UNF_SpawnActorComponent*> Spawners;
	NF_GetCompositionComponents(this, Spawners);
	if (Spawners.Num() == 1) { Data.DisplayRadius = FMath::Max(Data.DisplayRadius, Spawners[0]->GetPayloadRadius()); }
	return true;
}

bool ANF_SkillExecutionActor::ValidateProjectileDirection(AActor* Avatar, FVector Direction) const
{
	if (HasGroundTravel())
	{
		TArray<UNF_GroundTravelComponent*> Travels; TArray<USphereComponent*> CollisionSpheres;
		NF_GetCompositionComponents(this, Travels); NF_GetCompositionComponents(this, CollisionSpheres);
		if (Travels.Num() != 1 || CollisionSpheres.Num() != 1) { return false; }
		const float Radius = HasAnyFlags(RF_ClassDefaultObject)
			? CollisionSpheres[0]->GetUnscaledSphereRadius() * CollisionSpheres[0]->GetRelativeScale3D().GetAbsMin()
			: CollisionSpheres[0]->GetScaledSphereRadius();
		FVector Location, Heading;
		return Travels[0]->CalculateStart(Avatar, Direction, Radius, Location, Heading);
	}
	TArray<UNF_ProjectileLaunchComponent*> Launches;
	TArray<UProjectileMovementComponent*> Movements;
	TArray<UShapeComponent*> Shapes;
	NF_GetCompositionComponents(this, Launches); NF_GetCompositionComponents(this, Movements); NF_GetCompositionComponents(this, Shapes);
	if (Launches.Num() != 1 || Movements.Num() != 1 || Shapes.Num() != 1) { return false; }
	FVector Location;
	FVector Velocity;
	const float Radius = UNF_ProjectileLaunchComponent::GetCollisionRadius(Shapes[0], HasAnyFlags(RF_ClassDefaultObject));
	return Launches[0]->CalculateLaunch(Avatar, Direction, Radius, Movements[0]->MaxSpeed, Location, Velocity);
}

void ANF_SkillExecutionActor::HandleDetonated()
{
	if (!HasAuthority() || !Frame.bActive || bStopping) { return; }
	const FVector Location = GetActorLocation();
	if (auto* Spawner = FindComponentByClass<UNF_SpawnActorComponent>())
	{
		if (!Spawner->SpawnAtTransform(SourceAvatar, FTransform(GetActorRotation(), Location)))
		{
			UE_LOG(LogProject_NF, Warning, TEXT("[SkillExecution] Detonation payload spawn failed Execution=%s"), *GetName());
		}
		// Payload construction may synchronously cancel or destroy this projectile.
		if (!Frame.bActive || bStopping || IsActorBeingDestroyed()) { return; }
	}
	ApplyAttack(1);
	MulticastDetonation(Location, Frame.DisplayRadius);
	StopExecution();
}

void ANF_SkillExecutionActor::HandleGroundTravelEnded()
{
	if (auto* Detonation = FindComponentByClass<UNF_DetonationComponent>()) { Detonation->Detonate(); }
}

void ANF_SkillExecutionActor::MulticastDetonation_Implementation(FVector Location, float Radius)
{
	TArray<UStaticMeshComponent*> Meshes;
	GetComponents(Meshes);
	for (auto* Mesh : Meshes) { Mesh->SetVisibility(false, true); }
	if (auto* Detonation = FindComponentByClass<UNF_DetonationComponent>()) { Detonation->PlayCosmetic(Location, Radius); }
	if (GetNetMode() != NM_DedicatedServer) { DetonationCosmetic(Location, Radius); }
}
