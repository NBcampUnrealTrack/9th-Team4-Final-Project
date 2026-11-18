#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "NF_SoundLibrary.generated.h"

class AActor;
class USoundBase;
struct FGameplayCueParameters;

/**
 * Server -> every client sound, for code that runs only on the server (e.g. boss ability timers).
 * For anything that already runs on each client (anim notifies, OnRep, UI) use
 * NF Audio Subsystem's Play SFX At Location / Play SFX directly instead.
 * Attenuation comes from the sound asset itself (Sound Wave / Cue / MetaSound -> Attenuation Settings).
 */
UCLASS()
class PROJECT_NF_API UNF_SoundLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Call on the SERVER. Every client (and a listen-server host) plays Sound through UNF_AudioSubsystem,
	 * so the SFX / Master volume options apply. Sent as GameplayCue.Sound via SourceActor's AbilitySystemComponent,
	 * so SourceActor must have one (boss, monster, player).
	 * Location zero = SourceActor location. b2D = same loudness everywhere (Location ignored).
	 * Returns false (and logs) when not on the server or SourceActor has no ASC.
	 */
	UFUNCTION(BlueprintCallable, Category = "NF|Audio", meta = (AdvancedDisplay = "VolumeMultiplier,PitchMultiplier"))
	static bool PlaySoundForAll(AActor* SourceActor, USoundBase* Sound, FVector Location, bool b2D = false,
		float VolumeMultiplier = 1.0f, float PitchMultiplier = 1.0f);

	/** Used by UNFGC_Sound: plays what PlaySoundForAll packed into the cue parameters on this machine. */
	static void PlayFromCueParameters(const UObject* WorldContextObject, const FGameplayCueParameters& Parameters,
		const FVector& Location);
};
