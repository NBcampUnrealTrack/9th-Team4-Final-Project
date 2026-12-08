#include "NF_DisplaySettingsSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/ConfigCacheIni.h"
#include "Widgets/SWindow.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <Windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
	const TCHAR* DisplaySection = TEXT("NF.Display");
	const TCHAR* AutoFrameRateKey = TEXT("AutoFrameRate");

	// 주사율 조회 실패 시 사용할 FPS 제한
	constexpr float FallbackFrameRateLimit = 60.0f;
}

bool UNF_DisplaySettingsSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

void UNF_DisplaySettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	SupportedResolutions = { {1280, 720}, {1920, 1080}, {2560, 1440} };

	// 키가 없으면(첫 실행) 자동 모드
	bool bSavedAuto = true;
	if (GConfig && GConfig->GetBool(DisplaySection, AutoFrameRateKey, bSavedAuto, GGameUserSettingsIni))
	{
		bAutoFrameRate = bSavedAuto;
	}

	// 에디터(PIE)에서는 에디터 FPS를 건드리지 않는다.
	// 게임 창이 만들어진 뒤 모니터를 판별해야 하므로 첫 틱에 적용한다.
	if (bAutoFrameRate && CanChangeDisplaySettings() && !GIsEditor)
	{
		StartupTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &ThisClass::HandleStartupTick));
	}
}

void UNF_DisplaySettingsSubsystem::Deinitialize()
{
	if (StartupTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(StartupTickerHandle);
		StartupTickerHandle.Reset();
	}
	// 종료 중에는 창을 다시 바꾸지 않는다. 확인하지 않은 변경은 저장되지 않았으므로 다음 실행에 남지 않는다.
	bDisplayPending = false;
	Super::Deinitialize();
}

UNF_DisplaySettingsSubsystem* UNF_DisplaySettingsSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine && WorldContextObject
		? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UNF_DisplaySettingsSubsystem>() : nullptr;
}

UGameUserSettings* UNF_DisplaySettingsSubsystem::GetSettings() const
{
	return GEngine ? UGameUserSettings::GetGameUserSettings() : nullptr;
}

bool UNF_DisplaySettingsSubsystem::CanChangeDisplaySettings() const
{
	return !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

bool UNF_DisplaySettingsSubsystem::HandleStartupTick(float DeltaTime)
{
	StartupTickerHandle.Reset();
	if (bAutoFrameRate)
	{
		ApplyMonitorFrameRate();
	}
	return false; // 한 번만 실행
}

// ---------- 해상도 / 창 모드 ----------

FIntPoint UNF_DisplaySettingsSubsystem::GetScreenResolution() const
{
	const UGameUserSettings* Settings = GetSettings();
	return Settings ? Settings->GetScreenResolution() : FIntPoint::ZeroValue;
}

EWindowMode::Type UNF_DisplaySettingsSubsystem::GetWindowMode() const
{
	const UGameUserSettings* Settings = GetSettings();
	return Settings ? Settings->GetFullscreenMode() : EWindowMode::Windowed;
}

bool UNF_DisplaySettingsSubsystem::ApplyDisplay(const FIntPoint Resolution, const EWindowMode::Type WindowMode)
{
	UGameUserSettings* Settings = GetSettings();
	if (!Settings || !CanChangeDisplaySettings() || !SupportedResolutions.Contains(Resolution))
	{
		return false;
	}

	// 확인 대기 중에 다시 적용하면 최초 상태를 복원 기준으로 유지한다.
	if (bDisplayPending)
	{
		RevertDisplay();
	}

	PreviousResolution = Settings->GetScreenResolution();
	PreviousWindowMode = Settings->GetFullscreenMode();
	Settings->SetScreenResolution(Resolution);
	Settings->SetFullscreenMode(WindowMode);
	Settings->ApplyResolutionSettings(false);
	bDisplayPending = true;
	return true;
}

bool UNF_DisplaySettingsSubsystem::ConfirmDisplay()
{
	UGameUserSettings* Settings = GetSettings();
	if (!bDisplayPending || !Settings)
	{
		return false;
	}

	Settings->ConfirmVideoMode();
	Settings->SaveSettings();
	bDisplayPending = false;

	// 창 모드/해상도 변경으로 게임 창의 모니터가 바뀌었을 수 있다.
	if (bAutoFrameRate)
	{
		ApplyMonitorFrameRate();
	}
	return true;
}

bool UNF_DisplaySettingsSubsystem::RevertDisplay()
{
	if (!bDisplayPending)
	{
		return false;
	}

	bDisplayPending = false;
	if (UGameUserSettings* Settings = GetSettings())
	{
		Settings->SetScreenResolution(PreviousResolution);
		Settings->SetFullscreenMode(PreviousWindowMode);
		Settings->ApplyResolutionSettings(false);
	}
	return true;
}

// ---------- FPS ----------

float UNF_DisplaySettingsSubsystem::GetFrameRateLimit() const
{
	const UGameUserSettings* Settings = GetSettings();
	return Settings ? Settings->GetFrameRateLimit() : 0.0f;
}

void UNF_DisplaySettingsSubsystem::SetFrameRateLimit(const float InFrameRateLimit)
{
	UGameUserSettings* Settings = GetSettings();
	// SaveSettings가 확인 전 해상도까지 저장하므로 해상도 확인 대기 중에는 막는다.
	if (!Settings || !CanChangeDisplaySettings() || bDisplayPending)
	{
		return;
	}

	bAutoFrameRate = false;
	const float SafeLimit = FMath::IsFinite(InFrameRateLimit) ? FMath::Max(InFrameRateLimit, 0.0f) : 0.0f;
	Settings->SetFrameRateLimit(SafeLimit);
	Settings->ApplyNonResolutionSettings();
	Settings->SaveSettings();
	SaveFrameRateMode();
}

void UNF_DisplaySettingsSubsystem::SetAutoFrameRate()
{
	if (!CanChangeDisplaySettings() || bDisplayPending)
	{
		return;
	}

	bAutoFrameRate = true;
	ApplyMonitorFrameRate();
	SaveFrameRateMode();
}

void UNF_DisplaySettingsSubsystem::ApplyMonitorFrameRate()
{
	UGameUserSettings* Settings = GetSettings();
	if (!Settings || !CanChangeDisplaySettings() || bDisplayPending)
	{
		return;
	}

	const int32 RefreshRate = GetMonitorRefreshRate();
	const float NewLimit = RefreshRate > 0 ? static_cast<float>(RefreshRate) : FallbackFrameRateLimit;
	UE_LOG(LogTemp, Display, TEXT("[DisplaySettings] Auto frame rate: monitor %d Hz -> FPS limit %.0f"), RefreshRate, NewLimit);

	if (!FMath::IsNearlyEqual(Settings->GetFrameRateLimit(), NewLimit))
	{
		Settings->SetFrameRateLimit(NewLimit);
		Settings->ApplyNonResolutionSettings();
		Settings->SaveSettings();
	}
}

// ---------- 그래픽 품질 ----------

int32 UNF_DisplaySettingsSubsystem::GetGraphicsQualityLevel() const
{
	const UGameUserSettings* Settings = GetSettings();
	return Settings ? Settings->GetOverallScalabilityLevel() : -1;
}

bool UNF_DisplaySettingsSubsystem::SetGraphicsQualityLevel(const int32 Level)
{
	UGameUserSettings* Settings = GetSettings();
	// SaveSettings가 확인 전 해상도까지 저장하므로 해상도 확인 대기 중에는 막는다.
	if (!Settings || !CanChangeDisplaySettings() || bDisplayPending)
	{
		return false;
	}

	Settings->SetOverallScalabilityLevel(FMath::Clamp(Level, 0, 4));
	Settings->ApplyNonResolutionSettings();
	Settings->SaveSettings();
	UE_LOG(LogTemp, Display, TEXT("[DisplaySettings] Graphics quality -> %d"), Settings->GetOverallScalabilityLevel());
	return true;
}

void UNF_DisplaySettingsSubsystem::SaveFrameRateMode() const
{
	if (!GConfig)
	{
		return;
	}
	GConfig->SetBool(DisplaySection, AutoFrameRateKey, bAutoFrameRate, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

int32 UNF_DisplaySettingsSubsystem::GetMonitorRefreshRate() const
{
#if PLATFORM_WINDOWS
	// 게임 창이 있는 모니터를 우선 사용하고, 창이 없으면 주 모니터를 사용한다.
	HMONITOR Monitor = nullptr;
	if (GEngine && GEngine->GameViewport)
	{
		const TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
		const TSharedPtr<FGenericWindow> NativeWindow = Window.IsValid() ? Window->GetNativeWindow() : nullptr;
		if (NativeWindow.IsValid() && NativeWindow->GetOSWindowHandle())
		{
			Monitor = MonitorFromWindow(static_cast<HWND>(NativeWindow->GetOSWindowHandle()), MONITOR_DEFAULTTOPRIMARY);
		}
	}

	MONITORINFOEXW MonitorInfo;
	FMemory::Memzero(MonitorInfo);
	MonitorInfo.cbSize = sizeof(MONITORINFOEXW);
	const WCHAR* DeviceName = nullptr;
	if (Monitor && GetMonitorInfoW(Monitor, &MonitorInfo))
	{
		DeviceName = MonitorInfo.szDevice;
	}

	DEVMODEW DevMode;
	FMemory::Memzero(DevMode);
	DevMode.dmSize = sizeof(DEVMODEW);
	// DeviceName이 nullptr이면 주 모니터. 0/1 Hz는 "하드웨어 기본값"이라 사용할 수 없다.
	if (EnumDisplaySettingsW(DeviceName, ENUM_CURRENT_SETTINGS, &DevMode) && DevMode.dmDisplayFrequency > 1)
	{
		return static_cast<int32>(DevMode.dmDisplayFrequency);
	}
#endif
	return 0;
}
