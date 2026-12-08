#include "NF_SensitivitySettingsSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ConfigCacheIni.h"

namespace NF_SensitivitySettings
{
	const TCHAR* ConfigSection = TEXT("NF.Sensitivity");
	const TCHAR* MouseKey = TEXT("Mouse");
	const TCHAR* ZoomKey = TEXT("Zoom");
}

void UNF_SensitivitySettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadSettings();
}

void UNF_SensitivitySettingsSubsystem::Deinitialize()
{
	SaveIfDirty();
	Super::Deinitialize();
}

UNF_SensitivitySettingsSubsystem* UNF_SensitivitySettingsSubsystem::Get(const UObject* WorldContextObject)
{
	if (const ULocalPlayer* LocalPlayer = Cast<ULocalPlayer>(WorldContextObject))
	{
		return LocalPlayer->GetSubsystem<UNF_SensitivitySettingsSubsystem>();
	}
	// 플레이어 컨트롤러에서 부르면 그 컨트롤러의 로컬 플레이어를 쓴다(분할 화면 대비).
	if (const APlayerController* PC = Cast<APlayerController>(WorldContextObject))
	{
		const ULocalPlayer* LocalPlayer = PC->GetLocalPlayer();
		return LocalPlayer ? LocalPlayer->GetSubsystem<UNF_SensitivitySettingsSubsystem>() : nullptr;
	}
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const ULocalPlayer* LocalPlayer = World ? World->GetFirstLocalPlayerFromController() : nullptr;
	return LocalPlayer ? LocalPlayer->GetSubsystem<UNF_SensitivitySettingsSubsystem>() : nullptr;
}

void UNF_SensitivitySettingsSubsystem::SetMouseSensitivity(float Value, bool bSave)
{
	const float Clamped = FMath::Clamp(Value, MinMouseSensitivity, MaxMouseSensitivity);
	if (bHasMouseSensitivity && FMath::IsNearlyEqual(Clamped, MouseSensitivity)) return;

	MouseSensitivity = Clamped;
	bHasMouseSensitivity = true;
	bDirty = true;
	if (bSave) SaveIfDirty();
	OnSensitivityChanged.Broadcast();
}

void UNF_SensitivitySettingsSubsystem::SetZoomSensitivity(float Value, bool bSave)
{
	const float Clamped = FMath::Clamp(Value, MinZoomSensitivity, MaxZoomSensitivity);
	if (bHasZoomSensitivity && FMath::IsNearlyEqual(Clamped, ZoomSensitivity)) return;

	ZoomSensitivity = Clamped;
	bHasZoomSensitivity = true;
	bDirty = true;
	if (bSave) SaveIfDirty();
	OnSensitivityChanged.Broadcast();
}

void UNF_SensitivitySettingsSubsystem::ResetToDefault()
{
	if (!bHasMouseSensitivity && !bHasZoomSensitivity) return;

	bHasMouseSensitivity = false;
	bHasZoomSensitivity = false;
	MouseSensitivity = DefaultMouseSensitivity;
	ZoomSensitivity = DefaultZoomSensitivity;
	bDirty = true;
	SaveIfDirty();
	OnSensitivityChanged.Broadcast();
}

void UNF_SensitivitySettingsSubsystem::SaveIfDirty()
{
	if (!bDirty) return;
	bDirty = false;
	SaveSettings();
}

void UNF_SensitivitySettingsSubsystem::LoadSettings()
{
	MouseSensitivity = DefaultMouseSensitivity;
	ZoomSensitivity = DefaultZoomSensitivity;
	bHasMouseSensitivity = false;
	bHasZoomSensitivity = false;
	if (GConfig == nullptr) return;

	float Saved = 0.f;
	if (GConfig->GetFloat(NF_SensitivitySettings::ConfigSection, NF_SensitivitySettings::MouseKey, Saved, GGameUserSettingsIni))
	{
		MouseSensitivity = FMath::Clamp(Saved, MinMouseSensitivity, MaxMouseSensitivity);
		bHasMouseSensitivity = true;
	}
	if (GConfig->GetFloat(NF_SensitivitySettings::ConfigSection, NF_SensitivitySettings::ZoomKey, Saved, GGameUserSettingsIni))
	{
		ZoomSensitivity = FMath::Clamp(Saved, MinZoomSensitivity, MaxZoomSensitivity);
		bHasZoomSensitivity = true;
	}
}

void UNF_SensitivitySettingsSubsystem::SaveSettings()
{
	if (GConfig == nullptr) return;

	if (bHasMouseSensitivity) GConfig->SetFloat(NF_SensitivitySettings::ConfigSection, NF_SensitivitySettings::MouseKey, MouseSensitivity, GGameUserSettingsIni);
	else GConfig->RemoveKey(NF_SensitivitySettings::ConfigSection, NF_SensitivitySettings::MouseKey, GGameUserSettingsIni);

	if (bHasZoomSensitivity) GConfig->SetFloat(NF_SensitivitySettings::ConfigSection, NF_SensitivitySettings::ZoomKey, ZoomSensitivity, GGameUserSettingsIni);
	else GConfig->RemoveKey(NF_SensitivitySettings::ConfigSection, NF_SensitivitySettings::ZoomKey, GGameUserSettingsIni);

	GConfig->Flush(false, GGameUserSettingsIni);
}
