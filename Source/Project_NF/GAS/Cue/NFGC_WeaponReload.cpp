#include "GAS/Cue/NFGC_WeaponReload.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Core/Audio/NF_AudioSubsystem.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"

ANFGC_WeaponReload::ANFGC_WeaponReload()
{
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
	if (bPlaybackStarted)
		return true;

	if (IsValid(MyTarget) == false)
		return false;
	
	UWorld* World = MyTarget->GetWorld();
	if (IsValid(World) == false || World->GetNetMode() == NM_DedicatedServer)
		return false;

	const APawn* TargetPawn = Cast<APawn>(MyTarget);
	if (IsValid(TargetPawn) == false || TargetPawn->IsLocallyControlled() == false)
		return false;
	
	const UNF_WeaponDataAsset* Data = Cast<UNF_WeaponDataAsset>(Parameters.SourceObject.Get());
	if (IsValid(Data) == false || IsValid(Data->ReloadSound) == false)
		return false;
	
	UNF_AudioSubsystem* Audio = UNF_AudioSubsystem::Get(MyTarget);
	if (IsValid(Audio) == false)
		return false;

	ReloadAudioComponent = UGameplayStatics::SpawnSound2D(
		MyTarget,
		Data->ReloadSound,
		Audio->GetMasterVolume() * Audio->GetSFXVolume(),
		1.0f,
		0.0f,
		nullptr,
		false,
		true);

	bPlaybackStarted = IsValid(ReloadAudioComponent);
	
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
