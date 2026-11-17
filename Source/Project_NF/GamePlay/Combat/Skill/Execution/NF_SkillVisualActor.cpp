#include "GamePlay/Combat/Skill/Execution/NF_SkillVisualActor.h"

#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

bool FNF_SkillVisualSettings::IsValid() const
{
	return !LocationOffset.ContainsNaN() && !RotationOffset.ContainsNaN() && !Scale.ContainsNaN()
		&& Scale.GetMin() > 0.f && FMath::IsFinite(InstantDuration) && InstantDuration >= 0.05f
		&& FMath::IsFinite(CleanupDelay) && CleanupDelay >= 0.1f;
}

ANF_SkillVisualActor::ANF_SkillVisualActor()
{
	bReplicates = true;
	bNetUseOwnerRelevancy = true;
	SetReplicateMovement(true);
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot")));
	SetActorEnableCollision(false);
	SetCanBeDamaged(false);
}

bool ANF_SkillVisualActor::InitializeVisual(AActor* Avatar, const FNF_SkillVisualSettings& InSettings, bool bInstant)
{
	if (!HasAuthority() || !::IsValid(Avatar) || !InSettings.IsValid() || HasActorBegunPlay()) { return false; }
	SourceAvatar = Avatar;
	SetOwner(Avatar);
	SetReplicates(true);
	SetReplicateMovement(true);
	bNetUseOwnerRelevancy = true;
	Settings = InSettings;
	bInstantVisual = bInstant;
	return true;
}

void ANF_SkillVisualActor::BeginPlay()
{
	Super::BeginPlay();
	SetActorEnableCollision(false);
	if (HasAuthority())
	{
		if (!::IsValid(SourceAvatar)) { Destroy(); return; }
		SourceAvatar->OnDestroyed.AddDynamic(this, &ThisClass::HandleSourceDestroyed);
		if (Settings.bAttachToAvatar)
		{
			USceneComponent* Parent = SourceAvatar->GetRootComponent();
			if (!Settings.MeshName.IsNone())
			{
				TArray<USceneComponent*> Components;
				SourceAvatar->GetComponents(Components);
				for (auto* Component : Components) { if (Component->GetFName() == Settings.MeshName) { Parent = Component; break; } }
			}
			else if (auto* Character = Cast<ACharacter>(SourceAvatar))
			{
				if (Character->GetMesh()) { Parent = Character->GetMesh(); }
			}
			if (Parent)
			{
				AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, Settings.SocketName);
				SetActorRelativeTransform(FTransform(Settings.RotationOffset, Settings.LocationOffset, Settings.Scale));
			}
		}
		if (bInstantVisual) { GetWorldTimerManager().SetTimer(InstantTimer, this, &ThisClass::StopVisual, Settings.InstantDuration, false); }
	}
	if (bStopped) { StopLocalVisual(); }
	else if (GetNetMode() != NM_DedicatedServer) { VisualStarted(); }
}

void ANF_SkillVisualActor::StopVisual()
{
	if (!HasAuthority() || bStopped) { return; }
	bStopped = true;
	GetWorldTimerManager().ClearTimer(InstantTimer);
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	StopLocalVisual();
	FlushNetDormancy();
	ForceNetUpdate();
	SetLifeSpan(Settings.CleanupDelay);
}

void ANF_SkillVisualActor::OnRep_Stopped()
{
	if (bStopped && HasActorBegunPlay()) { StopLocalVisual(); }
}

void ANF_SkillVisualActor::StopLocalVisual()
{
	if (bLocalStopped || GetNetMode() == NM_DedicatedServer) { return; }
	bLocalStopped = true;
	TArray<UNiagaraComponent*> Niagara;
	GetComponents(Niagara);
	for (auto* Component : Niagara) { Component->Deactivate(); }
	TArray<UParticleSystemComponent*> Cascade;
	GetComponents(Cascade);
	for (auto* Component : Cascade) { Component->DeactivateSystem(); }
	VisualStopped();
}

void ANF_SkillVisualActor::HandleSourceDestroyed(AActor* DestroyedActor) { StopVisual(); }

void ANF_SkillVisualActor::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(InstantTimer);
	if (::IsValid(SourceAvatar)) { SourceAvatar->OnDestroyed.RemoveDynamic(this, &ThisClass::HandleSourceDestroyed); }
	StopLocalVisual();
	Super::EndPlay(Reason);
}

void ANF_SkillVisualActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_SkillVisualActor, SourceAvatar);
	DOREPLIFETIME(ANF_SkillVisualActor, Settings);
	DOREPLIFETIME(ANF_SkillVisualActor, bStopped);
}
