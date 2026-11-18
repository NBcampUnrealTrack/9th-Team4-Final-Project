#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "NFGC_Sound.generated.h"

/**
 * Receiving side of UNF_SoundLibrary::PlaySoundForAll. GC_Sound (tag GameplayCue.Sound) plays the sound the
 * server sent, on every client (dedicated servers skip it), through UNF_AudioSubsystem.
 * Team members do not need to touch this; call Play Sound For All on the server instead.
 * Location: Parameters.Location, or the cue target's location when it is zero.
 */
UCLASS(Blueprintable, Abstract)
class PROJECT_NF_API UNFGC_Sound : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	virtual bool HandlesEvent(EGameplayCueEvent::Type EventType) const override;
	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

protected:
	/**
	 * Called on every client when the cue executes. The parent plays the sound sent by PlaySoundForAll.
	 * A Blueprint child with its own tag can override this and wire its own nodes, e.g.
	 * Get NF Audio Subsystem (World Context = Target) -> Play SFX At Location.
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Sound")
	void PlayCueSound(AActor* Target, FVector Location, const FGameplayCueParameters& Parameters) const;
	virtual void PlayCueSound_Implementation(AActor* Target, FVector Location, const FGameplayCueParameters& Parameters) const;
};
