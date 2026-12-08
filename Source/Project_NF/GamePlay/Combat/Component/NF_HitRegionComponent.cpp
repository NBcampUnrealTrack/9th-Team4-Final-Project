#include "NF_HitRegionComponent.h"
#include "NF_HitRegionDataAsset.h"
#include "Common/GAS/Tags/NFTag_Armor.h"
#include "Common/GAS/Tags/NFTag_AttackType.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameplayEffect.h"
#include "GamePlay/Armor/Data/NF_ArmorTypes.h"

UNF_HitRegionComponent::UNF_HitRegionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UNF_HitRegionComponent::BeginPlay()
{
	Super::BeginPlay();

	ConfigureProjectileCollision();
}

USkeletalMeshComponent* UNF_HitRegionComponent::GetHitMesh() const
{
	if (!IsValid(GetOwner())) return nullptr;
	
	if (IsValid(HitRegionData))
	{
		if (HitRegionData->HitMeshComponentName.IsNone())
		{
			if (const ACharacter* Character = Cast<ACharacter>(GetOwner())) return Character->GetMesh();
			return nullptr;
		}
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(GetOwner());
		for (USkeletalMeshComponent* Mesh : Meshes)
		{
			if (Mesh->GetFName() == HitRegionData->HitMeshComponentName) return Mesh;
		}
		return nullptr;
	}
	return nullptr;
}

FGameplayTag UNF_HitRegionComponent::ResolveHitRegion(const FHitResult& Hit) const
{
	const USkeletalMeshComponent* Mesh = GetHitMesh();
	
	if (!IsValid(Mesh) || !Mesh->GetPhysicsAsset() || Hit.GetComponent() != Mesh
		|| Hit.BoneName.IsNone() || Mesh->GetBoneIndex(Hit.BoneName) == INDEX_NONE)
	{
		return NFTag_Armor::Hit_Region_Unknown;
	}
	
	if (IsValid(HitRegionData))
	{
		const FGameplayTag* Region = HitRegionData->BoneToRegion.Find(Hit.BoneName);
		if (Region && Region->IsValid()) return *Region;
		return NFTag_Armor::Hit_Region_Unknown;
	}
	
	return NFTag_Armor::Hit_Region_Unknown;
}

float UNF_HitRegionComponent::GetDamageMultiplier(const FGameplayEffectSpec& Spec) const
{
	// 직접 명중한 무기 피해에만 적용한다. 지속 피해나 파생 피해는 부위만으로 증폭하지 않는다.
	if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority() || Spec.GetPeriod() > 0.0f
		|| !Spec.GetDynamicAssetTags().HasTagExact(NFTag_AttackType::Attack_Type_Weapon)) return 1.0f;
	
	if (!IsValid(HitRegionData)) return 1.0f;

	// 서버에서 확정한 부위를 사용한다. 충돌 본을 다시 판정하지 않는다.
	FGameplayTag MatchedRegion;
	for (const auto& Entry : HitRegionData->RegionDamageMultipliers)
	{
		if (!Entry.Key.IsValid() || Entry.Key == NFTag_Armor::Hit_Region_Unknown) continue;
		if (!Spec.GetDynamicAssetTags().HasTagExact(Entry.Key)) continue;
		// 여러 부위가 담긴 잘못된 Spec은 맵 순서에 의존하지 않고 기본 피해를 적용한다.
		if (MatchedRegion.IsValid()) return 1.0f;
		MatchedRegion = Entry.Key;
	}
	return HitRegionData->GetDamageMultiplier(MatchedRegion);
}

void UNF_HitRegionComponent::ConfigureProjectileCollision()
{
	if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority()) return;
	
	USkeletalMeshComponent* Mesh = GetHitMesh();
	if (!IsValid(Mesh) || !Mesh->GetPhysicsAsset()) return;
	
	TInlineComponentArray<UPrimitiveComponent*> Primitives(GetOwner());
	for (UPrimitiveComponent* Primitive : Primitives)
	{
		ECollisionResponse Response = ECR_Ignore;
		if (Primitive == Mesh) Response = ECR_Block;
		Primitive->SetCollisionResponseToChannel(NF_WeaponProjectileChannel, Response);
	}
	
	if (Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
	
	else if (Mesh->GetCollisionEnabled() == ECollisionEnabled::PhysicsOnly)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
}
