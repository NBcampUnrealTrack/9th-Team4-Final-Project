#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketAttachLibrary.h"

#include "Project_NF.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketDataAsset.h"
#include "PhysicsEngine/PhysicsAsset.h"

namespace
{
	void ApplySkeletalTrinket(USkeletalMeshComponent* SkeletalMesh, const UNF_TrinketDataAsset& Trinket)
	{
		if (SkeletalMesh->GetSkeletalMeshAsset() != Trinket.SkeletalMesh)
		{
			SkeletalMesh->SetSkeletalMeshAsset(Trinket.SkeletalMesh);
		}

		SkeletalMesh->SetAllBodiesSimulatePhysics(false);
		const bool bSimulate = Trinket.PhysicsRootBone.IsNone() == false &&
			IsValid(SkeletalMesh->GetPhysicsAsset()) &&
			SkeletalMesh->GetBoneIndex(Trinket.PhysicsRootBone) != INDEX_NONE;
		if (bSimulate == false)
		{
			SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			return;
		}

		// 물리 바디는 시뮬레이션만 하고 월드·캐릭터와는 충돌하지 않는다.
		SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
		SkeletalMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		SkeletalMesh->SetAllBodiesBelowSimulatePhysics(Trinket.PhysicsRootBone, true, true);
		SkeletalMesh->SetAllBodiesBelowPhysicsBlendWeight(Trinket.PhysicsRootBone, 1.f, false, true);
	}
}

UMeshComponent* FNF_TrinketAttachLibrary::Apply(UMeshComponent* Existing, UStaticMeshComponent* WeaponMesh,
	const UNF_TrinketDataAsset* Trinket, const FNF_TrinketMount& Mount)
{
	AActor* WeaponActor = IsValid(WeaponMesh) ? WeaponMesh->GetOwner() : nullptr;
	const bool bUseSkeletal = IsValid(Trinket) && IsValid(Trinket->SkeletalMesh);
	if (IsValid(WeaponActor) == false || IsValid(Trinket) == false || (bUseSkeletal == false && IsValid(Trinket->Mesh) == false))
	{
		Destroy(Existing);
		return nullptr;
	}

	// 다른 액터에 붙어 있거나 메시 종류가 다르면 버리고 무기 액터 소유로 새로 만든다.
	UClass* MeshClass = bUseSkeletal ? USkeletalMeshComponent::StaticClass() : UStaticMeshComponent::StaticClass();
	UMeshComponent* TrinketMesh = Existing;
	if (IsValid(TrinketMesh) && (TrinketMesh->GetOwner() != WeaponActor || TrinketMesh->GetClass() != MeshClass))
	{
		Destroy(TrinketMesh);
		TrinketMesh = nullptr;
	}

	if (IsValid(TrinketMesh) == false)
	{
		TrinketMesh = NewObject<UMeshComponent>(WeaponActor, MeshClass, NAME_None, RF_Transient);
		TrinketMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TrinketMesh->SetGenerateOverlapEvents(false);
		TrinketMesh->SetCanEverAffectNavigation(false);
		TrinketMesh->SetReceivesDecals(false);
		TrinketMesh->SetupAttachment(WeaponMesh);
		TrinketMesh->RegisterComponent();
	}

	if (Mount.SocketName.IsNone() == false && WeaponMesh->DoesSocketExist(Mount.SocketName) == false)
	{
		UE_LOG(LogProject_NF, Verbose, TEXT("[Trinket] %s 메시에 소켓 %s가 없어 메시 원점 기준으로 붙입니다."),
			*GetNameSafe(WeaponMesh->GetStaticMesh()), *Mount.SocketName.ToString());
	}

	TrinketMesh->AttachToComponent(WeaponMesh, FAttachmentTransformRules::KeepRelativeTransform, Mount.SocketName);
	// 메시 피벗 보정 → 무기별 장착 위치 순서로 적용한다.
	TrinketMesh->SetRelativeTransform(Trinket->MeshTransform * Mount.Offset);

	if (UStaticMeshComponent* StaticMesh = Cast<UStaticMeshComponent>(TrinketMesh))
	{
		StaticMesh->SetStaticMesh(Trinket->Mesh);
	}
	else if (USkeletalMeshComponent* SkeletalMesh = Cast<USkeletalMeshComponent>(TrinketMesh))
	{
		ApplySkeletalTrinket(SkeletalMesh, *Trinket);
	}
	return TrinketMesh;
}

void FNF_TrinketAttachLibrary::Destroy(UMeshComponent* TrinketMesh)
{
	if (IsValid(TrinketMesh))
	{
		TrinketMesh->DestroyComponent();
	}
}
