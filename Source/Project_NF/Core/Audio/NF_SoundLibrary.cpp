#include "Core/Audio/NF_SoundLibrary.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Core/Audio/NF_AudioSubsystem.h"
#include "GameFramework/Actor.h"
#include "GameplayEffectTypes.h"
#include "Common/GAS/Tags/NFGameplayCueTags.h"
#include "Project_NF.h"
#include "Sound/SoundBase.h"

namespace
{
	// FGameplayCueParameters has no sound fields; these replicated fields carry the playback options.
	// AbilityLevel defaults to 1 (not replicated when 1), so 1 = 3D and 2 = 2D.
	constexpr int32 SoundCueLevel3D = 1;
	constexpr int32 SoundCueLevel2D = 2;
}

bool UNF_SoundLibrary::PlaySoundForAll(AActor* SourceActor, USoundBase* Sound, const FVector Location, const bool b2D,
	const float VolumeMultiplier, const float PitchMultiplier)
{
	if (!IsValid(Sound) || !IsValid(SourceActor))
	{
		return false;
	}
	if (!SourceActor->HasAuthority())
	{
		UE_LOG(LogProject_NF, Warning,
			TEXT("[NFSound] PlaySoundForAll(%s) called on a client by %s. Call it on the server, or play it locally with Play SFX At Location."),
			*GetNameSafe(Sound), *GetNameSafe(SourceActor));
		return false;
	}
	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(SourceActor);
	if (!ASC)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[NFSound] PlaySoundForAll(%s): %s has no AbilitySystemComponent."),
			*GetNameSafe(Sound), *GetNameSafe(SourceActor));
		return false;
	}
	FGameplayCueParameters Parameters;
	Parameters.SourceObject = Sound;                       // replicated asset reference
	Parameters.Location = Location;                        // zero -> cue target location
	Parameters.RawMagnitude = FMath::Max(VolumeMultiplier, 0.0f);
	Parameters.NormalizedMagnitude = FMath::Max(PitchMultiplier, 0.01f);
	Parameters.AbilityLevel = b2D ? SoundCueLevel2D : SoundCueLevel3D;
	Parameters.Instigator = SourceActor;
	Parameters.EffectCauser = SourceActor;
	ASC->ExecuteGameplayCue(NFGameplayCueTags::GameplayCue_Sound, Parameters);
	return true;
}

void UNF_SoundLibrary::PlayFromCueParameters(const UObject* WorldContextObject, const FGameplayCueParameters& Parameters,
	const FVector& Location)
{
	USoundBase* Sound = const_cast<USoundBase*>(Cast<USoundBase>(Parameters.SourceObject.Get()));
	UNF_AudioSubsystem* Audio = UNF_AudioSubsystem::Get(WorldContextObject);
	if (!IsValid(Sound) || !Audio)
	{
		return;
	}
	const float Volume = Parameters.RawMagnitude;
	const float Pitch = Parameters.NormalizedMagnitude > 0.0f ? Parameters.NormalizedMagnitude : 1.0f;
	if (Parameters.AbilityLevel == SoundCueLevel2D)
	{
		Audio->PlaySFX(Sound, Volume, Pitch);
		return;
	}
	// No attenuation override: the sound asset's own Attenuation Settings apply.
	Audio->PlaySFXAtLocation(Sound, Location, FRotator::ZeroRotator, Volume, Pitch);
}
