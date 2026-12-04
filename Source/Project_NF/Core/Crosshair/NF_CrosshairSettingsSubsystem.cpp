#include "Core/Crosshair/NF_CrosshairSettingsSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Misc/ConfigCacheIni.h"

DEFINE_LOG_CATEGORY_STATIC(LogNFCrosshairSettings, Log, All);

namespace NF_CrosshairSettings
{
	const TCHAR* ConfigSection = TEXT("NF.Crosshair");
	const TCHAR* PresetKey = TEXT("Preset");

	FNF_CrosshairPreset MakePreset(const TCHAR* Id, const TCHAR* DisplayName, const TCHAR* ClassPath)
	{
		FNF_CrosshairPreset Preset;
		Preset.Id = Id;
		Preset.DisplayName = FText::FromString(DisplayName);
		Preset.WidgetClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(ClassPath));
		return Preset;
	}
}

UNF_CrosshairSettingsSubsystem::UNF_CrosshairSettingsSubsystem()
{
	using namespace NF_CrosshairSettings;

	// ini에 Presets가 있으면 그 값으로 덮어써진다.
	Presets = {
		MakePreset(TEXT("Default"), TEXT("기본"),
			TEXT("/Game/ProjectNF/Dev/UI/HUD/Crosshair/WBP_NF_CrosshairWidget.WBP_NF_CrosshairWidget_C")),
		MakePreset(TEXT("X"), TEXT("X자"),
			TEXT("/Game/ProjectNF/Dev/UI/HUD/Crosshair/WBP_NF_XCrosshairWidget.WBP_NF_XCrosshairWidget_C")),
		MakePreset(TEXT("Arc"), TEXT("호"),
			TEXT("/Game/ProjectNF/Dev/UI/HUD/Crosshair/WBP_NF_ArcCrosshairWidget.WBP_NF_ArcCrosshairWidget_C")),
		MakePreset(TEXT("Circle"), TEXT("원형"),
			TEXT("/Game/ProjectNF/Dev/UI/HUD/Crosshair/WBP_NF_CircleCrosshairWidget.WBP_NF_CircleCrosshairWidget_C")),
		MakePreset(TEXT("Dot"), TEXT("점"),
			TEXT("/Game/ProjectNF/Dev/UI/HUD/Crosshair/WBP_NF_DotCrosshairWidget.WBP_NF_DotCrosshairWidget_C")),
	};
}

void UNF_CrosshairSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadSettings();
}

UNF_CrosshairSettingsSubsystem* UNF_CrosshairSettingsSubsystem::Get(const UObject* WorldContextObject)
{
	if (const ULocalPlayer* LocalPlayer = Cast<ULocalPlayer>(WorldContextObject))
	{
		return LocalPlayer->GetSubsystem<UNF_CrosshairSettingsSubsystem>();
	}
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const ULocalPlayer* LocalPlayer = World ? World->GetFirstLocalPlayerFromController() : nullptr;
	return LocalPlayer ? LocalPlayer->GetSubsystem<UNF_CrosshairSettingsSubsystem>() : nullptr;
}

int32 UNF_CrosshairSettingsSubsystem::GetSelectedPresetIndex() const
{
	return Presets.IndexOfByPredicate([this](const FNF_CrosshairPreset& Preset) { return Preset.Id == SelectedPresetId; });
}

bool UNF_CrosshairSettingsSubsystem::SelectPreset(FName PresetId)
{
	if (PresetId == SelectedPresetId || FindPreset(PresetId) == nullptr) return false;

	SelectedPresetId = PresetId;
	SaveSettings();
	OnCrosshairPresetChanged.Broadcast();
	return true;
}

bool UNF_CrosshairSettingsSubsystem::SelectPresetByIndex(int32 Index)
{
	return Presets.IsValidIndex(Index) && SelectPreset(Presets[Index].Id);
}

void UNF_CrosshairSettingsSubsystem::ResetToDefault()
{
	SelectPreset(GetFallbackPresetId());
}

TSubclassOf<UUserWidget> UNF_CrosshairSettingsSubsystem::GetSelectedCrosshairClass() const
{
	const FNF_CrosshairPreset* Preset = FindPreset(SelectedPresetId);
	return Preset ? LoadPresetClass(*Preset) : nullptr;
}

TSubclassOf<UUserWidget> UNF_CrosshairSettingsSubsystem::LoadPresetClass(const FNF_CrosshairPreset& Preset)
{
	if (Preset.WidgetClass.IsNull()) return nullptr;

	UClass* Loaded = Preset.WidgetClass.LoadSynchronous();
	if (Loaded == nullptr)
	{
		UE_LOG(LogNFCrosshairSettings, Warning, TEXT("크로스헤어 '%s' WBP를 불러오지 못했습니다: %s"),
			*Preset.Id.ToString(), *Preset.WidgetClass.ToString());
	}
	return Loaded;
}

const FNF_CrosshairPreset* UNF_CrosshairSettingsSubsystem::FindPreset(FName PresetId) const
{
	return Presets.FindByPredicate([PresetId](const FNF_CrosshairPreset& Preset) { return Preset.Id == PresetId; });
}

FName UNF_CrosshairSettingsSubsystem::GetFallbackPresetId() const
{
	if (FindPreset(DefaultPresetId)) return DefaultPresetId;
	return Presets.Num() > 0 ? Presets[0].Id : NAME_None;
}

void UNF_CrosshairSettingsSubsystem::LoadSettings()
{
	using namespace NF_CrosshairSettings;

	SelectedPresetId = GetFallbackPresetId();
	if (GConfig == nullptr) return;

	FString Saved;
	if (GConfig->GetString(ConfigSection, PresetKey, Saved, GGameUserSettingsIni))
	{
		const FName SavedId(*Saved);
		// 목록에서 빠진 프리셋이 저장돼 있으면 기본값을 쓴다.
		if (FindPreset(SavedId)) SelectedPresetId = SavedId;
	}
}

void UNF_CrosshairSettingsSubsystem::SaveSettings() const
{
	using namespace NF_CrosshairSettings;

	if (GConfig == nullptr) return;

	if (SelectedPresetId == GetFallbackPresetId())
	{
		GConfig->RemoveKey(ConfigSection, PresetKey, GGameUserSettingsIni);
	}
	else
	{
		GConfig->SetString(ConfigSection, PresetKey, *SelectedPresetId.ToString(), GGameUserSettingsIni);
	}
	GConfig->Flush(false, GGameUserSettingsIni);
}
