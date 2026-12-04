#include "Core/Audio/NF_AudioSubsystem.h"

#include "AudioDeviceManager.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	bool CanPlayAudio(const UWorld* World)
	{
		return IsValid(World) && World->GetNetMode() != NM_DedicatedServer;
	}

	float SanitizeNonNegative(const float Value, const float Fallback)
	{
		return FMath::IsFinite(Value) ? FMath::Max(0.0f, Value) : Fallback;
	}

	float SanitizePitch(const float Pitch)
	{
		return FMath::IsFinite(Pitch) ? FMath::Max(0.01f, Pitch) : 1.0f;
	}

	float SanitizeVolumeSetting(const float Value)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, 0.0f, 1.0f) : 1.0f;
	}
}

void UNF_AudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	float Value = 1.0f;
	if (GConfig->GetFloat(TEXT("NF.Audio"), TEXT("Master"), Value, GGameUserSettingsIni)) MasterVolume = SanitizeVolumeSetting(Value);
	if (GConfig->GetFloat(TEXT("NF.Audio"), TEXT("SFX"), Value, GGameUserSettingsIni)) SFXVolume = SanitizeVolumeSetting(Value);
	if (GConfig->GetFloat(TEXT("NF.Audio"), TEXT("BGM"), Value, GGameUserSettingsIni)) BGMVolume = SanitizeVolumeSetting(Value);

	// Every map gets the saved volumes as soon as it is loaded (title, lobby, match server travel).
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ThisClass::HandlePostLoadMap);
}

void UNF_AudioSubsystem::SaveVolumeSettings()
{
	GConfig->SetFloat(TEXT("NF.Audio"), TEXT("Master"), MasterVolume, GGameUserSettingsIni);
	GConfig->SetFloat(TEXT("NF.Audio"), TEXT("SFX"), SFXVolume, GGameUserSettingsIni);
	GConfig->SetFloat(TEXT("NF.Audio"), TEXT("BGM"), BGMVolume, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void UNF_AudioSubsystem::Deinitialize()
{
	if (PostLoadMapHandle.IsValid())
	{
		FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
		PostLoadMapHandle.Reset();
	}
	if (UWorld* PushedWorld = MixPushedWorld.Get(); IsValid(PushedWorld) && IsValid(VolumeMix))
	{
		UGameplayStatics::PopSoundMixModifier(PushedWorld, VolumeMix);
	}
	MixPushedWorld.Reset();

	if (IsValid(CurrentBGMComponent))
	{
		CurrentBGMComponent->Stop();
		CurrentBGMComponent = nullptr;
	}
	if (IsValid(CurrentAmbientComponent))
	{
		CurrentAmbientComponent->Stop();
		CurrentAmbientComponent = nullptr;
	}

	Super::Deinitialize();
}

UNF_AudioSubsystem* UNF_AudioSubsystem::Get(const UObject* WorldContextObject)
{
	if (!IsValid(WorldContextObject))
	{
		return nullptr;
	}

	const UWorld* World = WorldContextObject->GetWorld();
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return IsValid(GameInstance) ? GameInstance->GetSubsystem<UNF_AudioSubsystem>() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// Volume mix

void UNF_AudioSubsystem::EnsureVolumeMix()
{
	if (!IsValid(VolumeMix))
	{
		VolumeMix = NewObject<USoundMix>(this, TEXT("NF_VolumeMix"));
		// Option sliders must react immediately; the per-class override below supplies its own short fade.
		VolumeMix->FadeInTime = 0.0f;
		VolumeMix->FadeOutTime = 0.0f;
	}
	if (!IsValid(BGMSoundClass))
	{
		// Root class (no parent) so the Master-class override below never scales music a second time.
		BGMSoundClass = NewObject<USoundClass>(this, TEXT("NF_BGM"));
		// Runtime-created classes are not registered by PostLoad, so register them with the audio devices manually.
		if (FAudioDeviceManager* DeviceManager = GEngine ? GEngine->GetAudioDeviceManager() : nullptr)
		{
			DeviceManager->RegisterSoundClass(BGMSoundClass);
		}
	}
	if (!IsValid(DefaultSoundClass))
	{
		// Sounds with no explicit class (and engine/plugin sounds) use the project's default class: Master.
		if (const UAudioSettings* AudioSettings = GetDefault<UAudioSettings>())
		{
			DefaultSoundClass = AudioSettings->GetDefaultSoundClass();
		}
	}
}

void UNF_AudioSubsystem::ApplyVolumeMix(const float FadeTime)
{
	UWorld* World = GetWorld();
	if (!CanPlayAudio(World))
	{
		return;
	}
	EnsureVolumeMix();
	if (!IsValid(VolumeMix))
	{
		return;
	}

	const float SafeFade = SanitizeNonNegative(FadeTime, 0.1f);
	if (IsValid(DefaultSoundClass))
	{
		// bApplyToChildren: sound classes parented under Master follow the SFX slider as well.
		UGameplayStatics::SetSoundMixClassOverride(World, VolumeMix, DefaultSoundClass,
			MasterVolume * SFXVolume, 1.0f, SafeFade, true);
	}
	if (IsValid(BGMSoundClass))
	{
		UGameplayStatics::SetSoundMixClassOverride(World, VolumeMix, BGMSoundClass,
			MasterVolume * BGMVolume, 1.0f, SafeFade, false);
	}

	if (MixPushedWorld.Get() != World)
	{
		// Pop first so the modifier is never stacked twice on the same audio device.
		UGameplayStatics::PopSoundMixModifier(World, VolumeMix);
		UGameplayStatics::PushSoundMixModifier(World, VolumeMix);
		MixPushedWorld = World;
	}
}

void UNF_AudioSubsystem::HandlePostLoadMap(UWorld* LoadedWorld)
{
	if (IsValid(LoadedWorld) && LoadedWorld->GetGameInstance() == GetGameInstance())
	{
		ApplyVolumeMix(0.0f);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Playback

UAudioComponent* UNF_AudioSubsystem::PlaySFX(
	USoundBase* Sound,
	const float Volume,
	const float Pitch,
	const float StartTime,
	const bool bAutoDestroy)
{
	UWorld* World = GetWorld();
	if (!IsValid(Sound) || !CanPlayAudio(World))
	{
		return nullptr;
	}
	ApplyVolumeMix();

	// Master/SFX volume is applied by the SoundMix, so only the caller's own volume is used here.
	return UGameplayStatics::SpawnSound2D(
		World,
		Sound,
		SanitizeNonNegative(Volume, 1.0f),
		SanitizePitch(Pitch),
		SanitizeNonNegative(StartTime, 0.0f),
		nullptr,
		false,
		bAutoDestroy);
}

UAudioComponent* UNF_AudioSubsystem::PlayMusic(USoundBase* Sound, const float Volume, const bool bAutoDestroy)
{
	UWorld* World = GetWorld();
	if (!IsValid(Sound) || !CanPlayAudio(World))
	{
		return nullptr;
	}
	ApplyVolumeMix();

	UAudioComponent* Component = UGameplayStatics::CreateSound2D(
		World, Sound, SanitizeNonNegative(Volume, 1.0f), 1.0f, 0.0f, nullptr, false, bAutoDestroy);
	if (!IsValid(Component))
	{
		return nullptr;
	}
	// The class must be set before Play: an active sound keeps the class it started with.
	Component->SoundClassOverride = BGMSoundClass;
	Component->Play(0.0f);
	return Component;
}

void UNF_AudioSubsystem::PlaySFXAtLocation(
	USoundBase* Sound,
	const FVector Location,
	const FRotator Rotation,
	const float Volume,
	const float Pitch,
	const float StartTime,
	USoundAttenuation* AttenuationSettings,
	USoundConcurrency* ConcurrencySettings)
{
	UWorld* World = GetWorld();
	if (!IsValid(Sound) || !CanPlayAudio(World))
	{
		return;
	}
	ApplyVolumeMix();

	UGameplayStatics::PlaySoundAtLocation(
		World,
		Sound,
		Location,
		Rotation,
		SanitizeNonNegative(Volume, 1.0f),
		SanitizePitch(Pitch),
		SanitizeNonNegative(StartTime, 0.0f),
		AttenuationSettings,
		ConcurrencySettings);
}

void UNF_AudioSubsystem::PlayBGM(USoundBase* Sound, const float FadeDuration, const float Volume)
{
	UWorld* World = GetWorld();
	if (!IsValid(Sound) || !CanPlayAudio(World))
	{
		return;
	}
	ApplyVolumeMix();

	const float SafeFadeDuration = SanitizeNonNegative(FadeDuration, 1.0f);
	CurrentBGMBaseVolume = SanitizeNonNegative(Volume, 1.0f);
	const float TargetVolume = GetBGMVolumeMultiplier();

	if (IsValid(CurrentBGMComponent) && CurrentBGMComponent->IsPlaying()
		&& CurrentBGMComponent->GetSound() == Sound)
	{
		CurrentBGMComponent->SetVolumeMultiplier(TargetVolume);
		return;
	}

	UAudioComponent* PreviousComponent = CurrentBGMComponent;
	UAudioComponent* NewComponent = UGameplayStatics::CreateSound2D(
		World, Sound, TargetVolume, 1.0f, 0.0f, nullptr, true, true);
	if (!IsValid(NewComponent))
	{
		return;
	}

	NewComponent->SoundClassOverride = BGMSoundClass;
	CurrentBGMComponent = NewComponent;
	NewComponent->FadeIn(SafeFadeDuration, BGMDuckMultiplier);

	if (IsValid(PreviousComponent) && PreviousComponent->IsPlaying())
	{
		PreviousComponent->FadeOut(SafeFadeDuration, 0.0f);
	}
}

void UNF_AudioSubsystem::StopBGM(const float FadeOutDuration)
{
	UAudioComponent* ComponentToStop = CurrentBGMComponent;
	CurrentBGMComponent = nullptr;
	if (!IsValid(ComponentToStop) || !ComponentToStop->IsPlaying())
	{
		return;
	}

	ComponentToStop->FadeOut(SanitizeNonNegative(FadeOutDuration, 1.0f), 0.0f);
}

void UNF_AudioSubsystem::PlayAmbient(USoundBase* Sound, const float FadeDuration, const float Volume)
{
	UWorld* World = GetWorld();
	if (!IsValid(Sound) || !CanPlayAudio(World))
	{
		return;
	}
	ApplyVolumeMix();

	const float SafeFadeDuration = SanitizeNonNegative(FadeDuration, 1.0f);
	CurrentAmbientBaseVolume = SanitizeNonNegative(Volume, 1.0f);
	const float TargetVolume = GetEffectiveAmbientVolume();

	if (IsValid(CurrentAmbientComponent) && CurrentAmbientComponent->IsPlaying()
		&& CurrentAmbientComponent->GetSound() == Sound)
	{
		CurrentAmbientComponent->SetVolumeMultiplier(TargetVolume);
		return;
	}

	UAudioComponent* PreviousComponent = CurrentAmbientComponent;
	UAudioComponent* NewComponent = UGameplayStatics::CreateSound2D(
		World, Sound, TargetVolume, 1.0f, 0.0f, nullptr, true, true);
	if (!IsValid(NewComponent))
	{
		return;
	}

	CurrentAmbientComponent = NewComponent;
	NewComponent->FadeIn(SafeFadeDuration, 1.0f);

	if (IsValid(PreviousComponent) && PreviousComponent->IsPlaying())
	{
		PreviousComponent->FadeOut(SafeFadeDuration, 0.0f);
	}
}

void UNF_AudioSubsystem::StopAmbient(const float FadeOutDuration)
{
	UAudioComponent* ComponentToStop = CurrentAmbientComponent;
	CurrentAmbientComponent = nullptr;
	if (!IsValid(ComponentToStop) || !ComponentToStop->IsPlaying())
	{
		return;
	}

	ComponentToStop->FadeOut(SanitizeNonNegative(FadeOutDuration, 1.0f), 0.0f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Volume settings

void UNF_AudioSubsystem::SetMasterVolume(const float InVolume)
{
	MasterVolume = SanitizeVolumeSetting(InVolume);
	ApplyVolumeMix();
}

void UNF_AudioSubsystem::SetSFXVolume(const float InVolume)
{
	SFXVolume = SanitizeVolumeSetting(InVolume);
	ApplyVolumeMix();
}

void UNF_AudioSubsystem::SetBGMVolume(const float InVolume)
{
	BGMVolume = SanitizeVolumeSetting(InVolume);
	ApplyVolumeMix();
}

void UNF_AudioSubsystem::SetAmbientVolume(const float InVolume)
{
	AmbientVolume = SanitizeVolumeSetting(InVolume);
	if (IsValid(CurrentAmbientComponent))
	{
		CurrentAmbientComponent->SetVolumeMultiplier(GetEffectiveAmbientVolume());
	}
}

void UNF_AudioSubsystem::SetBGMDuckMultiplier(const float InMultiplier, const float FadeDuration)
{
	BGMDuckMultiplier = FMath::IsFinite(InMultiplier) ? FMath::Clamp(InMultiplier, 0.0f, 1.0f) : 1.0f;
	if (IsValid(CurrentBGMComponent))
	{
		CurrentBGMComponent->AdjustVolume(
			SanitizeNonNegative(FadeDuration, 0.25f),
			BGMDuckMultiplier);
	}
}

float UNF_AudioSubsystem::GetBGMVolumeMultiplier() const
{
	// Master/BGM volume comes from the SoundMix (BGM class); this is only the caller's per-track volume.
	return CurrentBGMBaseVolume;
}

float UNF_AudioSubsystem::GetEffectiveAmbientVolume() const
{
	// Master/SFX volume comes from the SoundMix (default class); AmbientVolume is an extra per-ambient scale.
	return CurrentAmbientBaseVolume * AmbientVolume;
}
