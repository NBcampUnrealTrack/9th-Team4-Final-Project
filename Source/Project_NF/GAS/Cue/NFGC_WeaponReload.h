#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Actor.h"
#include "NFGC_WeaponReload.generated.h"

class UAudioComponent;

/** Add for reload start, remove on both completion and cancellation. */
UCLASS(Blueprintable)
class PROJECT_NF_API ANFGC_WeaponReload : public AGameplayCueNotify_Actor
{
	GENERATED_BODY()
public:
	ANFGC_WeaponReload();
	virtual bool OnActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) override;
	virtual bool WhileActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) override;
	virtual bool OnRemove_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool Recycle() override;

private:
	bool StartReloadSound(AActor* MyTarget, const FGameplayCueParameters& Parameters);
	void StopReloadSound();
	bool bPlaybackStarted = false;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ReloadAudioComponent;
};
