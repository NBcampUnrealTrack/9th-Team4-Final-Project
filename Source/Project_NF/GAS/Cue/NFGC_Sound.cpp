#include "GAS/Cue/NFGC_Sound.h"

#include "Core/Audio/NF_SoundLibrary.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

bool UNFGC_Sound::HandlesEvent(EGameplayCueEvent::Type EventType) const
{
	return EventType == EGameplayCueEvent::Executed;
}

bool UNFGC_Sound::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	// Sound is client-side presentation only; the dedicated server has nobody to hear it.
	const UWorld* World = IsValid(MyTarget) ? MyTarget->GetWorld() : nullptr;
	if (!IsValid(World) || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	const FVector Location = Parameters.Location.IsZero() ? MyTarget->GetActorLocation() : FVector(Parameters.Location);
	UE_LOG(LogTemp, Display, TEXT("[NFGC_SoundDiag] %s executed on %s at %s"), *GetNameSafe(GetClass()),
		*GetNameSafe(MyTarget), *Location.ToString());
	PlayCueSound(MyTarget, Location, Parameters);
	return true;
}

void UNFGC_Sound::PlayCueSound_Implementation(AActor* Target, const FVector Location,
	const FGameplayCueParameters& Parameters) const
{
	UNF_SoundLibrary::PlayFromCueParameters(Target, Parameters, Location);
}
