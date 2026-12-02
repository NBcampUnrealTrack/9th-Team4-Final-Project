#include "GamePlay/Combat/Skill/Execution/NF_SkillVisualActor.h"

#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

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

bool ANF_SkillVisualActor::InitializeVisual(AActor* Avatar, const FNF_SkillVisualSettings& InSettings, bool bInstant,
	bool bCharge, ANF_SkillVisualActor* PreviousVisual)
{
	if (!HasAuthority() || !::IsValid(Avatar) || !InSettings.IsValid() || HasActorBegunPlay()) { return false; }
	SourceAvatar = Avatar;
	SetOwner(Avatar);
	SetReplicates(true);
	SetReplicateMovement(true);
	bNetUseOwnerRelevancy = true;
	Settings = InSettings;
	bInstantVisual = bInstant;
	bChargeVisual = bCharge;
	PrecedingVisual = PreviousVisual;
	bHasPrecedingVisual = ::IsValid(PreviousVisual);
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
	if (bStopped) { TryFinishTransition(); }
	else { TryStartLocalVisual(); }
}

USkeletalMeshComponent* ANF_SkillVisualActor::GetSourceVisualMesh() const
{
	if (!::IsValid(SourceAvatar)) { return nullptr; }
	TArray<USkeletalMeshComponent*> Meshes;
	SourceAvatar->GetComponents(Meshes);
	// MeshName은 GA가 부착용 애니메이션 메시 이름으로 채우기도 한다.
	// 머티리얼 연출은 그 이름보다 실제 표시 메시를 우선한다.
	for (auto* Mesh : Meshes)
	{
		if (::IsValid(Mesh) && Mesh->GetFName() == FName(TEXT("VisualMesh"))) { return Mesh; }
	}
	const FName PreferredName = Settings.MeshName;
	for (auto* Mesh : Meshes)
	{
		if (::IsValid(Mesh) && Mesh->GetFName() == PreferredName) { return Mesh; }
	}
	// 명시한 메시가 아직 없으면 다른 메시를 변경하지 않고 준비를 기다린다.
	if (!Settings.MeshName.IsNone()) { return nullptr; }
	if (auto* Character = Cast<ACharacter>(SourceAvatar)) { return Character->GetMesh(); }
	return Meshes.IsEmpty() ? nullptr : Meshes[0];
}

void ANF_SkillVisualActor::OnRep_VisualReady()
{
	TryStartLocalVisual();
}

void ANF_SkillVisualActor::TryStartLocalVisual()
{
	if (!HasActorBegunPlay() || bLocalStarted || bLocalStopped || bStopped
		|| GetNetMode() == NM_DedicatedServer || IsActorBeingDestroyed()) { return; }
	// 참조 복제가 늦으면 OnRep에서 재시도한다. 캐릭터 메시 등록이 늦는 경우도 기다린다.
	auto* Mesh = GetSourceVisualMesh();
	const bool bNeedsMesh = Cast<ACharacter>(SourceAvatar) || !Settings.MeshName.IsNone() || SourceVisualMaterialOverride;
	if (!::IsValid(SourceAvatar) || (bHasPrecedingVisual && !::IsValid(PrecedingVisual))
		|| (bNeedsMesh && (!::IsValid(Mesh) || !Mesh->IsRegistered()))
		|| (SourceVisualMaterialOverride && Mesh && !Mesh->GetSkinnedAsset()))
	{
		if (!GetWorldTimerManager().IsTimerActive(VisualReadyTimer))
		{
			GetWorldTimerManager().SetTimer(VisualReadyTimer, this, &ThisClass::TryStartLocalVisual, 0.05f, true);
		}
		return;
	}
	GetWorldTimerManager().ClearTimer(VisualReadyTimer);
	bLocalStarted = true;
	if (SourceVisualMaterialOverride && Mesh)
	{
		MaterialMesh = Mesh;
		for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
		{
			UMaterialInterface* Original = Mesh->GetMaterial(Index);
			// 차징 MID 대신 연출 전의 원래 머티리얼을 인계한다.
			if (::IsValid(PrecedingVisual) && PrecedingVisual->MaterialMesh == Mesh
				&& PrecedingVisual->OriginalMaterials.IsValidIndex(Index)
				&& PrecedingVisual->AppliedMaterials.IsValidIndex(Index)
				&& Original == PrecedingVisual->AppliedMaterials[Index])
			{
				Original = PrecedingVisual->OriginalMaterials[Index];
			}
			OriginalMaterials.Add(Original);
			AppliedMaterials.Add(Mesh->CreateDynamicMaterialInstance(Index, SourceVisualMaterialOverride));
		}
	}
	if (SourceVisualMaterialOverride) { SetSourceRevealProgress(bChargeVisual ? 1.f : 0.f); }
	VisualStarted();
	if (::IsValid(PrecedingVisual) && PrecedingVisual->bStopped) { PrecedingVisual->TryFinishTransition(); }
}

void ANF_SkillVisualActor::SetSourceRevealProgress(float Progress)
{
	if (!bLocalStarted || bLocalStopped || !FMath::IsFinite(Progress)) { return; }
	auto* Mesh = GetSourceVisualMesh();
	if (!::IsValid(Mesh) || MaterialMesh != Mesh) { return; }
	const FBoxSphereBounds Bounds = Mesh->Bounds;
	Mesh->SetScalarParameterValueOnMaterials(TEXT("RevealBottomZ"), Bounds.Origin.Z - Bounds.BoxExtent.Z);
	Mesh->SetScalarParameterValueOnMaterials(TEXT("RevealHeight"), FMath::Max(2.f * Bounds.BoxExtent.Z, 1.f));
	Mesh->SetScalarParameterValueOnMaterials(TEXT("RevealProgress"), FMath::Clamp(Progress, 0.f, 1.f));
}

void ANF_SkillVisualActor::StopVisualAfter(ANF_SkillVisualActor* NextVisual)
{
	if (!HasAuthority() || bStopped) { return; }
	FollowingVisual = NextVisual;
	bWaitForFollowingVisual = ::IsValid(NextVisual);
	StopVisual();
}

void ANF_SkillVisualActor::TryFinishTransition()
{
	if (!bStopped || bLocalStopped || GetNetMode() == NM_DedicatedServer) { return; }
	if (TransitionDeadline == 0.) { TransitionDeadline = GetWorld()->GetTimeSeconds() + 2.; }
	const bool bSuccessorPending = !::IsValid(FollowingVisual)
		|| (!FollowingVisual->bLocalStarted && !FollowingVisual->bStopped && !FollowingVisual->bLocalStopped);
	if (bWaitForFollowingVisual && bSuccessorPending && ::IsValid(SourceAvatar)
		&& GetWorld()->GetTimeSeconds() < TransitionDeadline)
	{
		if (!GetWorldTimerManager().IsTimerActive(TransitionTimer))
		{
			GetWorldTimerManager().SetTimer(TransitionTimer, this, &ThisClass::TryFinishTransition, 0.02f, true);
		}
		return;
	}
	GetWorldTimerManager().ClearTimer(TransitionTimer);
	StopLocalVisual();
}

void ANF_SkillVisualActor::RestoreSourceMaterials()
{
	if (::IsValid(MaterialMesh))
	{
		for (int32 Index = 0; Index < OriginalMaterials.Num(); ++Index)
		{
			// 연출 도중 다른 시스템이 교체한 슬롯은 덮어쓰지 않는다.
			if (AppliedMaterials.IsValidIndex(Index) && AppliedMaterials[Index]
				&& MaterialMesh->GetMaterial(Index) == AppliedMaterials[Index])
			{
				MaterialMesh->SetMaterial(Index, OriginalMaterials[Index]);
			}
		}
	}
	MaterialMesh = nullptr;
	OriginalMaterials.Reset();
	AppliedMaterials.Reset();
}

void ANF_SkillVisualActor::StopVisual()
{
	if (!HasAuthority() || bStopped) { return; }
	bStopped = true;
	GetWorldTimerManager().ClearTimer(InstantTimer);
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	TryFinishTransition();
	FlushNetDormancy();
	ForceNetUpdate();
	SetLifeSpan(Settings.CleanupDelay + (bWaitForFollowingVisual ? 2.f : 0.f));
}

void ANF_SkillVisualActor::OnRep_Stopped()
{
	if (bStopped && HasActorBegunPlay()) { TryFinishTransition(); }
}

void ANF_SkillVisualActor::StopLocalVisual()
{
	if (bLocalStopped || GetNetMode() == NM_DedicatedServer) { return; }
	bLocalStopped = true;
	GetWorldTimerManager().ClearTimer(VisualReadyTimer);
	GetWorldTimerManager().ClearTimer(TransitionTimer);
	TArray<UNiagaraComponent*> Niagara;
	GetComponents(Niagara);
	for (auto* Component : Niagara) { Component->Deactivate(); }
	TArray<UParticleSystemComponent*> Cascade;
	GetComponents(Cascade);
	for (auto* Component : Cascade) { Component->DeactivateSystem(); }
	VisualStopped();
	RestoreSourceMaterials();
}

void ANF_SkillVisualActor::HandleSourceDestroyed(AActor* DestroyedActor) { StopVisual(); }

void ANF_SkillVisualActor::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(InstantTimer);
	GetWorldTimerManager().ClearTimer(VisualReadyTimer);
	GetWorldTimerManager().ClearTimer(TransitionTimer);
	if (::IsValid(SourceAvatar)) { SourceAvatar->OnDestroyed.RemoveDynamic(this, &ThisClass::HandleSourceDestroyed); }
	StopLocalVisual();
	Super::EndPlay(Reason);
}

void ANF_SkillVisualActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_SkillVisualActor, SourceAvatar);
	DOREPLIFETIME(ANF_SkillVisualActor, Settings);
	DOREPLIFETIME(ANF_SkillVisualActor, PrecedingVisual);
	DOREPLIFETIME(ANF_SkillVisualActor, bHasPrecedingVisual);
	DOREPLIFETIME(ANF_SkillVisualActor, bChargeVisual);
	DOREPLIFETIME(ANF_SkillVisualActor, FollowingVisual);
	DOREPLIFETIME(ANF_SkillVisualActor, bWaitForFollowingVisual);
	DOREPLIFETIME(ANF_SkillVisualActor, bStopped);
}
