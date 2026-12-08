#include "NF_HitRegionComponent.h"
#include "NF_HitRegionDataAsset.h"
#include "Common/GAS/Tags/NFTag_Armor.h"
#include "Common/GAS/Tags/NFTag_AttackType.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameplayEffect.h"
#include "Player/Character/Component/NF_ArmorComponent.h"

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
	// 기존 에셋을 변경하지 않고 단계적으로 이전하기 위한 호환 경로.
	if (const UNF_ArmorComponent* Armor = GetOwner()->FindComponentByClass<UNF_ArmorComponent>())
	{
		return Armor->GetHitMesh();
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
	
	if (const UNF_ArmorComponent* Armor = GetOwner()->FindComponentByClass<UNF_ArmorComponent>())
	{
		switch (Armor->ResolveHitRegion(Hit.BoneName))
		{
		case ENF_ArmorSlot::HeadArmor: return NFTag_Armor::Hit_Region_Head;
		case ENF_ArmorSlot::BodyArmor: return NFTag_Armor::Hit_Region_Body;
		case ENF_ArmorSlot::LegArmor: return NFTag_Armor::Hit_Region_Leg;
		default: break;
		}
	}
	
	return NFTag_Armor::Hit_Region_Unknown;
}

float UNF_HitRegionComponent::GetDamageMultiplier(const FGameplayEffectSpec& Spec) const
{
	// 직접 명중한 무기 피해에만 적용한다. 지속 피해나 파생 피해는 부위만으로 증폭하지 않는다.
	if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority() || Spec.GetPeriod() > 0.0f
		|| !Spec.GetDynamicAssetTags().HasTagExact(NFTag_AttackType::Attack_Type_Weapon)) return 1.0f;
	
	const FHitResult* Hit = Spec.GetContext().GetHitResult();
	if (!Hit) return 1.0f;
	
	const FGameplayTag Region = ResolveHitRegion(*Hit);
	if (!Spec.GetDynamicAssetTags().HasTagExact(Region)) return 1.0f;
	
	const UNF_HitRegionDataAsset* Settings = HitRegionData;
	if (!IsValid(Settings)) Settings = GetDefault<UNF_HitRegionDataAsset>();
	
	return Settings->GetDamageMultiplier(Region);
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
