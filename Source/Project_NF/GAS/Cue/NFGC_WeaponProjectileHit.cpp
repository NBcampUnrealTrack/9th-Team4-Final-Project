#include "GAS/Cue/NFGC_WeaponProjectileHit.h"

#include "Core/Audio/NF_AudioSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"
#include "GamePlay/Combat/Projectiles/NF_ImpactEffectDataAsset.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"

UNFGC_WeaponProjectileHit::UNFGC_WeaponProjectileHit(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

bool UNFGC_WeaponProjectileHit::HandlesEvent(EGameplayCueEvent::Type EventType) const
{
	return EventType == EGameplayCueEvent::Executed;
}

bool UNFGC_WeaponProjectileHit::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	UWorld* World = IsValid(MyTarget) ? MyTarget->GetWorld() : nullptr;
	if (IsValid(World) == false || World->GetNetMode() == NM_DedicatedServer)
		return false;

	const UNF_WeaponDataAsset* Data = Cast<UNF_WeaponDataAsset>(Parameters.SourceObject.Get());
	if (IsValid(Data) == false || IsValid(Data->ImpactEffectData) == false)
		return false;

	const EPhysicalSurface SurfaceType = UPhysicalMaterial::DetermineSurfaceType(Parameters.PhysicalMaterial.Get());
	const FNF_ImpactEffectData& ImpactEffect = Data->ImpactEffectData->GetEffect(SurfaceType);
	UParticleSystem* Particle = ImpactEffect.Particle;
	USoundBase* Sound = ImpactEffect.Sound;
	const FVector ParticleScale = ImpactEffect.ParticleScale;

	bool bPlayedEffect = false;
	
	if (IsValid(Particle))
	{
		// 파티클의 +X 축을 표면 법선에 맞춘다. 투사체 제거 후에도 독립적으로 재생한다.
		UGameplayStatics::SpawnEmitterAtLocation(World, Particle, Parameters.Location,
			Parameters.Normal.Rotation(), ParticleScale, true);
		bPlayedEffect = true;
	}
	
	if (IsValid(Sound))
	{
		// 명중 위치에서 재생하고 SFX 볼륨 설정을 따른다.
		if (UNF_AudioSubsystem* Audio = UNF_AudioSubsystem::Get(MyTarget))
		{
			Audio->PlaySFXAtLocation(Sound, Parameters.Location, Parameters.Normal.Rotation());
			bPlayedEffect = true;
		}
	}
	
	if (IsValid(ImpactEffect.DecalMaterial))
	{
		// 데칼의 투영 방향은 표면 안쪽으로 향한다.
		UGameplayStatics::SpawnDecalAtLocation(World, ImpactEffect.DecalMaterial,
			ImpactEffect.DecalSize, Parameters.Location, (-Parameters.Normal).Rotation(),
			ImpactEffect.DecalLifeSpan);
		bPlayedEffect = true;
	}
	
	return bPlayedEffect;
}
