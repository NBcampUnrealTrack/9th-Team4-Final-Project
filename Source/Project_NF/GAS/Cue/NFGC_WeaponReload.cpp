#include "GAS/Cue/NFGC_WeaponReload.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Core/Audio/NF_AudioSubsystem.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"
#include "GAS/Tags/NFGameplayCueTags.h"

ANFGC_WeaponReload::ANFGC_WeaponReload()
{
	GameplayCueTag = NFGameplayCueTags::GameplayCue_Weapon_Reload;
	bAutoDestroyOnRemove = true;
	AutoDestroyDelay = 0.0f;
}

bool ANFGC_WeaponReload::OnActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters)
{
	return StartReloadSound(MyTarget, Parameters);
}

bool ANFGC_WeaponReload::WhileActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters)
{
	return StartReloadSound(MyTarget, Parameters);
}

bool ANFGC_WeaponReload::StartReloadSound(AActor* MyTarget, const FGameplayCueParameters& Parameters)
{
	// Add invokes both Active and WhileActive. Never start the same sound twice.
	if (bPlaybackStarted) return true;
	if (!IsValid(MyTarget) || MyTarget->GetNetMode() == NM_DedicatedServer) return false;
	const UNF_WeaponDataAsset* Data = Cast<UNF_WeaponDataAsset>(Parameters.SourceObject.Get());
	if (!IsValid(Data) || !IsValid(Data->ReloadSound)) return false;
	AActor* Weapon = Parameters.EffectCauser.Get();
	USceneComponent* AttachTo = IsValid(Weapon) ? Weapon->GetRootComponent() : MyTarget->GetRootComponent();
	if (UNF_AudioSubsystem* Audio = UNF_AudioSubsystem::Get(MyTarget))
	{
		// Keep controllable playback local to weapons; use the shared subsystem's volume settings.
		ReloadAudioComponent = UGameplayStatics::SpawnSoundAttached(Data->ReloadSound, AttachTo,
			NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset,
			true, Audio->GetMasterVolume() * Audio->GetSFXVolume(), 1.0f, 0.0f, nullptr, nullptr, true);
		bPlaybackStarted = IsValid(ReloadAudioComponent);
	}
	return bPlaybackStarted;
}

void ANFGC_WeaponReload::StopReloadSound()
{
	if (IsValid(ReloadAudioComponent)) ReloadAudioComponent->Stop();
	ReloadAudioComponent = nullptr;
	bPlaybackStarted = false;
}

bool ANFGC_WeaponReload::OnRemove_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters)
{
	StopReloadSound();
	return true;
}

bool ANFGC_WeaponReload::Recycle()
{
	StopReloadSound();
	return Super::Recycle();
}

void ANFGC_WeaponReload::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopReloadSound();
	Super::EndPlay(EndPlayReason);
}
