#include "UI/ViewModel/Settings/NF_OptionsViewModel.h"
#include "Core/Audio/NF_AudioSubsystem.h"
#include "Core/Settings/Display/NF_DisplaySettingsSubsystem.h"
#include "Core/Settings/Input/NF_KeyBindingSubsystem.h"
#include "Core/Settings/Crosshair/NF_CrosshairSettingsSubsystem.h"
#include "UI/ViewModel/Settings/NF_KeyBindingEntryViewModel.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
	// FrameRateChoices에서 "자동(모니터 주사율)"을 나타내는 값
	constexpr float AutoFrameRateChoice = -1.0f;

	// 그래픽 품질 하/중/상 -> 엔진 Scalability 단계(Medium/High/Epic)
	constexpr int32 GraphicsQualityLevels[] = { 1, 2, 3 };

	const TArray<FIntPoint>& GetResolutions(const UObject* Context)
	{
		static const TArray<FIntPoint> Empty;
		const auto* Display = UNF_DisplaySettingsSubsystem::Get(Context);
		return Display ? Display->GetSupportedResolutions() : Empty;
	}
}
UWorld* UNF_OptionsViewModel::GetWorld() const { return World.Get(); }

void UNF_OptionsViewModel::Initialize(UWorld* InWorld, ULocalPlayer* InLocalPlayer)
{
	if (bInitialized) return;
	World = InWorld;
	bInitialized = IsValid(InWorld);
	if (!bInitialized) return;
	const TArray<FString> Res = { TEXT("HD · 1280 × 720"), TEXT("FHD · 1920 × 1080"), TEXT("QHD · 2560 × 1440") };
	const TArray<FString> Modes = { TEXT("전체 화면"), TEXT("창 모드") };
	UE_MVVM_SET_PROPERTY_VALUE(ResolutionOptions, Res);
	UE_MVVM_SET_PROPERTY_VALUE(WindowModeOptions, Modes);
	RefreshDisplay();
	RefreshFrameRateLimit();
	const TArray<FString> Qualities = { TEXT("하"), TEXT("중"), TEXT("상") };
	UE_MVVM_SET_PROPERTY_VALUE(GraphicsQualityOptions, Qualities);
	UE_MVVM_SET_PROPERTY_VALUE(GraphicsQualityStatus, FText::GetEmpty());
	RefreshGraphicsQuality();
	if (auto* Audio = UNF_AudioSubsystem::Get(this))
	{
		UE_MVVM_SET_PROPERTY_VALUE(MasterVolume, Audio->GetMasterVolume());
		UE_MVVM_SET_PROPERTY_VALUE(SFXVolume, Audio->GetSFXVolume());
		UE_MVVM_SET_PROPERTY_VALUE(BGMVolume, Audio->GetBGMVolume());
	}
	UE_MVVM_SET_PROPERTY_VALUE(Status, FText::FromString(TEXT("해상도 적용 후 15초 이내에 변경을 유지해 주세요.")));
	UE_MVVM_SET_PROPERTY_VALUE(FrameRateStatus, FText::GetEmpty());
	UpdateAvailability();
	// 옵션창을 다시 열면 항상 첫 탭부터 보여준다.
	SetSelectedTab(0);
	ULocalPlayer* LocalPlayer = InLocalPlayer ? InLocalPlayer : InWorld->GetFirstLocalPlayerFromController();
	InitializeKeyBindings(LocalPlayer);
	InitializeCrosshair(LocalPlayer);
}
void UNF_OptionsViewModel::Shutdown()
{
	if (!bInitialized) return;
	ShutdownKeyBindings();
	ShutdownCrosshair();
	RevertDisplay();
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(RevertTimer);
	if (auto* Audio = UNF_AudioSubsystem::Get(this)) Audio->SaveVolumeSettings();
	bInitialized = false;
	UpdateAvailability();
	World.Reset();
}
void UNF_OptionsViewModel::UpdateAvailability()
{
	UE_MVVM_SET_PROPERTY_VALUE(bCanApplyFrameRate, bInitialized && !bDisplayPending && FrameRateChoices.IsValidIndex(FrameRateIndex));
}
void UNF_OptionsViewModel::SelectResolution(int32 Index)
{
	if (bInitialized && GetResolutions(this).IsValidIndex(Index)) UE_MVVM_SET_PROPERTY_VALUE(ResolutionIndex, Index);
}
void UNF_OptionsViewModel::SelectWindowMode(int32 Index)
{
	if (bInitialized && WindowModeOptions.IsValidIndex(Index)) UE_MVVM_SET_PROPERTY_VALUE(WindowModeIndex, Index);
}
void UNF_OptionsViewModel::SelectFrameRate(int32 Index)
{
	if (bInitialized && FrameRateChoices.IsValidIndex(Index)) UE_MVVM_SET_PROPERTY_VALUE(FrameRateIndex, Index);
	UpdateAvailability();
}
void UNF_OptionsViewModel::RefreshGraphicsQuality()
{
	const auto* Display = UNF_DisplaySettingsSubsystem::Get(this);
	const int32 Level = Display ? Display->GetGraphicsQualityLevel() : -1;
	int32 Index = INDEX_NONE;
	if (Level >= 0)
	{
		// Low(0)는 "하", Cinematic(4)은 "상"으로 보여 준다. 항목별 사용자 지정(-1)이면 선택 없음.
		Index = Level <= GraphicsQualityLevels[0] ? 0 : (Level >= GraphicsQualityLevels[2] ? 2 : 1);
	}
	UE_MVVM_SET_PROPERTY_VALUE(GraphicsQualityIndex, Index);
}
void UNF_OptionsViewModel::SelectGraphicsQuality(int32 Index)
{
	if (!bInitialized || Index < 0 || Index >= UE_ARRAY_COUNT(GraphicsQualityLevels)) return;
	auto* Display = UNF_DisplaySettingsSubsystem::Get(this);
	if (!Display) return;
	if (Display->GetGraphicsQualityLevel() == GraphicsQualityLevels[Index])
	{
		// 같은 단계를 다시 골랐거나 콤보박스를 코드에서 맞춘 경우: 다시 적용하지 않는다.
		RefreshGraphicsQuality();
		return;
	}
	if (bDisplayPending || !Display->SetGraphicsQualityLevel(GraphicsQualityLevels[Index]))
	{
		UE_MVVM_SET_PROPERTY_VALUE(GraphicsQualityStatus, FText::FromString(TEXT("해상도 변경을 먼저 유지하거나 복원해 주세요.")));
		RefreshGraphicsQuality();
		return;
	}
	RefreshGraphicsQuality();
	UE_MVVM_SET_PROPERTY_VALUE(GraphicsQualityStatus, FText::FromString(FString::Printf(
		TEXT("그래픽 품질을 '%s'(으)로 적용하고 저장했습니다."), *GraphicsQualityOptions[Index])));
}
void UNF_OptionsViewModel::RefreshDisplay()
{
	if (const auto* Display = UNF_DisplaySettingsSubsystem::Get(this))
	{
		UE_MVVM_SET_PROPERTY_VALUE(ResolutionIndex, Display->GetSupportedResolutions().IndexOfByKey(Display->GetScreenResolution()));
		const auto Mode = Display->GetWindowMode();
		UE_MVVM_SET_PROPERTY_VALUE(WindowModeIndex, Mode == EWindowMode::Fullscreen ? 0 : (Mode == EWindowMode::Windowed ? 1 : INDEX_NONE));
	}
}
void UNF_OptionsViewModel::RefreshFrameRateLimit()
{
	FrameRateChoices = {AutoFrameRateChoice,30,60,120,144,165,240,0};
	const auto* Display = UNF_DisplaySettingsSubsystem::Get(this);
	TArray<FString> Labels;
	for (float Value : FrameRateChoices)
	{
		if (Value == AutoFrameRateChoice)
		{
			const int32 RefreshRate = Display ? Display->GetMonitorRefreshRate() : 0;
			Labels.Add(RefreshRate > 0 ? FString::Printf(TEXT("자동 (모니터 %d Hz)"), RefreshRate) : FString(TEXT("자동 (모니터 주사율)")));
		}
		else
		{
			Labels.Add(Value == 0 ? FString(TEXT("무제한")) : FString::Printf(TEXT("%.0f FPS"), Value));
		}
	}
	int32 Selected = INDEX_NONE;
	if (Display)
	{
		if (Display->IsAutoFrameRate())
		{
			Selected = FrameRateChoices.IndexOfByKey(AutoFrameRateChoice);
		}
		else
		{
			const float Current = Display->GetFrameRateLimit();
			Selected = FrameRateChoices.IndexOfByPredicate([Current](float Value) { return Value >= 0.0f && FMath::IsNearlyEqual(Value, Current); });
			if (Selected == INDEX_NONE)
			{
				Selected = FrameRateChoices.Add(Current);
				Labels.Add(FString::Printf(TEXT("현재 설정: %g FPS"), Current));
			}
		}
	}
	UE_MVVM_SET_PROPERTY_VALUE(FrameRateOptions, Labels);
	UE_MVVM_SET_PROPERTY_VALUE(FrameRateIndex, Selected);
}
void UNF_OptionsViewModel::ApplyFrameRateLimit()
{
	if (!bInitialized) return;
	if (bDisplayPending)
	{
		UE_MVVM_SET_PROPERTY_VALUE(FrameRateStatus, FText::FromString(TEXT("해상도 변경을 먼저 유지하거나 복원해 주세요.")));
		return;
	}
	auto* Display = UNF_DisplaySettingsSubsystem::Get(this);
	if (!Display || !FrameRateChoices.IsValidIndex(FrameRateIndex)) return;
	if (FrameRateChoices[FrameRateIndex] == AutoFrameRateChoice)
	{
		Display->SetAutoFrameRate();
		UE_MVVM_SET_PROPERTY_VALUE(FrameRateStatus, FText::FromString(FString::Printf(
			TEXT("모니터 주사율에 맞춰 %.0f FPS로 적용하고 저장했습니다."), Display->GetFrameRateLimit())));
	}
	else
	{
		Display->SetFrameRateLimit(FrameRateChoices[FrameRateIndex]);
		UE_MVVM_SET_PROPERTY_VALUE(FrameRateStatus, FText::FromString(TEXT("FPS 제한을 적용하고 저장했습니다.")));
	}
}
void UNF_OptionsViewModel::ApplyDisplay()
{
	auto* Display = UNF_DisplaySettingsSubsystem::Get(this);
	const TArray<FIntPoint>& Resolutions = GetResolutions(this);
	if (!bInitialized || !GetWorld() || !Display || !Resolutions.IsValidIndex(ResolutionIndex) || !WindowModeOptions.IsValidIndex(WindowModeIndex)) return;
	if (GetWorld()->WorldType == EWorldType::PIE)
	{
		UE_MVVM_SET_PROPERTY_VALUE(Status, FText::FromString(TEXT("해상도 변경은 Standalone 또는 패키징 실행에서 확인해 주세요.")));
		return;
	}
	const FIntPoint Target = Resolutions[ResolutionIndex];
	const auto Mode = WindowModeIndex == 0 ? EWindowMode::Fullscreen : EWindowMode::Windowed;
	if (!Display->ApplyDisplay(Target, Mode)) return;
	UE_MVVM_SET_PROPERTY_VALUE(bDisplayPending, true);
	RefreshDisplay();
	UpdateAvailability();
	GetWorld()->GetTimerManager().SetTimer(RevertTimer, this, &ThisClass::RevertDisplay, 15.0f, false);
	UE_MVVM_SET_PROPERTY_VALUE(Status, FText::FromString(TEXT("15초 이내에 변경 유지를 누르세요. 미확인 시 자동 복원됩니다.")));
}
void UNF_OptionsViewModel::ConfirmDisplay()
{
	if (!bInitialized || !bDisplayPending) return;
	if (auto* Display = UNF_DisplaySettingsSubsystem::Get(this)) Display->ConfirmDisplay();
	UE_MVVM_SET_PROPERTY_VALUE(bDisplayPending, false);
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(RevertTimer);
	// 자동 FPS면 화면 변경 후 모니터 기준으로 다시 맞춰졌을 수 있다.
	RefreshFrameRateLimit();
	UpdateAvailability();
	UE_MVVM_SET_PROPERTY_VALUE(Status, FText::FromString(TEXT("화면 설정을 저장했습니다.")));
}
void UNF_OptionsViewModel::RevertDisplay()
{
	if (!bDisplayPending) return;
	UE_MVVM_SET_PROPERTY_VALUE(bDisplayPending, false);
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(RevertTimer);
	if (auto* Display = UNF_DisplaySettingsSubsystem::Get(this)) Display->RevertDisplay();
	RefreshDisplay();
	UpdateAvailability();
	UE_MVVM_SET_PROPERTY_VALUE(Status, FText::FromString(TEXT("이전 화면 설정으로 복원했습니다.")));
}
void UNF_OptionsViewModel::ChangeMaster(float Value)
{
	if (!bInitialized) return;
	Value = FMath::IsFinite(Value) ? FMath::Clamp(Value,0.f,1.f) : 1.f;
	if (auto* Audio = UNF_AudioSubsystem::Get(this)) Audio->SetMasterVolume(Value);
	UE_MVVM_SET_PROPERTY_VALUE(MasterVolume, Value);
}
void UNF_OptionsViewModel::ChangeSFX(float Value)
{
	if (!bInitialized) return;
	Value = FMath::IsFinite(Value) ? FMath::Clamp(Value,0.f,1.f) : 1.f;
	if (auto* Audio = UNF_AudioSubsystem::Get(this)) Audio->SetSFXVolume(Value);
	UE_MVVM_SET_PROPERTY_VALUE(SFXVolume, Value);
}
void UNF_OptionsViewModel::ChangeBGM(float Value)
{
	if (!bInitialized) return;
	Value = FMath::IsFinite(Value) ? FMath::Clamp(Value,0.f,1.f) : 1.f;
	if (auto* Audio = UNF_AudioSubsystem::Get(this)) Audio->SetBGMVolume(Value);
	UE_MVVM_SET_PROPERTY_VALUE(BGMVolume, Value);
}

#pragma region KeyBinding
void UNF_OptionsViewModel::InitializeKeyBindings(ULocalPlayer* InLocalPlayer)
{
	UNF_KeyBindingSubsystem* Subsystem = InLocalPlayer ? InLocalPlayer->GetSubsystem<UNF_KeyBindingSubsystem>() : nullptr;
	KeyBindingSubsystem = Subsystem;
	WaitingBindingId = NAME_None;
	UE_MVVM_SET_PROPERTY_VALUE(bIsWaitingForKey, false);
	UE_MVVM_SET_PROPERTY_VALUE(KeyBindingStatus, FText::FromString(TEXT("변경할 키 버튼을 누른 뒤 원하는 키를 입력하세요. (Esc: 취소)")));
	if (!Subsystem) return;

	TArray<TObjectPtr<UNF_KeyBindingEntryViewModel>> Entries;
	for (const FNF_KeyBindingInfo& Info : Subsystem->GetBindings())
	{
		UNF_KeyBindingEntryViewModel* Entry = NewObject<UNF_KeyBindingEntryViewModel>(this);
		Entry->Setup(this, Info.Id, Info.DisplayName);
		Entry->Refresh(Info.CurrentKey, Info.bIsDefault);
		Entries.Add(Entry);
	}
	UE_MVVM_SET_PROPERTY_VALUE(KeyBindings, Entries);

	KeyBindingsChangedHandle = Subsystem->OnKeyBindingsChanged.AddUObject(this, &ThisClass::RefreshKeyBindings);
	InputModeChangedHandle = Subsystem->OnInputModeChanged.AddUObject(this, &ThisClass::RefreshInputMode);
	RefreshInputMode();
}
void UNF_OptionsViewModel::RefreshInputMode()
{
	const UNF_KeyBindingSubsystem* Subsystem = KeyBindingSubsystem.Get();
	if (!Subsystem) return;
	auto ModeText = [](bool bToggle) { return FText::FromString(bToggle ? TEXT("한 번 누르기") : TEXT("누르고 있기")); };

	const bool bZoom = Subsystem->IsZoomToggleEnabled();
	UE_MVVM_SET_PROPERTY_VALUE(bIsZoomToggle, bZoom);
	UE_MVVM_SET_PROPERTY_VALUE(ZoomModeText, ModeText(bZoom));

	const bool bSprint = Subsystem->IsSprintToggleEnabled();
	UE_MVVM_SET_PROPERTY_VALUE(bIsSprintToggle, bSprint);
	UE_MVVM_SET_PROPERTY_VALUE(SprintModeText, ModeText(bSprint));

	const bool bWalk = Subsystem->IsWalkToggleEnabled();
	UE_MVVM_SET_PROPERTY_VALUE(bIsWalkToggle, bWalk);
	UE_MVVM_SET_PROPERTY_VALUE(WalkModeText, ModeText(bWalk));

	const bool bCrouch = Subsystem->IsCrouchToggleEnabled();
	UE_MVVM_SET_PROPERTY_VALUE(bIsCrouchToggle, bCrouch);
	UE_MVVM_SET_PROPERTY_VALUE(CrouchModeText, ModeText(bCrouch));
}
// 각 Set 함수: 서브시스템 값이 같아 알림이 없더라도 UI를 실제 값으로 맞추기 위해 마지막에 RefreshInputMode를 부른다.
void UNF_OptionsViewModel::SetZoomToggle(bool bEnabled)
{
	if (!bInitialized) return;
	if (UNF_KeyBindingSubsystem* Subsystem = KeyBindingSubsystem.Get()) Subsystem->SetZoomToggleEnabled(bEnabled);
	RefreshInputMode();
}
void UNF_OptionsViewModel::ToggleZoomMode()
{
	SetZoomToggle(!bIsZoomToggle);
}
void UNF_OptionsViewModel::SetSprintToggle(bool bEnabled)
{
	if (!bInitialized) return;
	if (UNF_KeyBindingSubsystem* Subsystem = KeyBindingSubsystem.Get()) Subsystem->SetSprintToggleEnabled(bEnabled);
	RefreshInputMode();
}
void UNF_OptionsViewModel::ToggleSprintMode()
{
	SetSprintToggle(!bIsSprintToggle);
}
void UNF_OptionsViewModel::SetWalkToggle(bool bEnabled)
{
	if (!bInitialized) return;
	if (UNF_KeyBindingSubsystem* Subsystem = KeyBindingSubsystem.Get()) Subsystem->SetWalkToggleEnabled(bEnabled);
	RefreshInputMode();
}
void UNF_OptionsViewModel::ToggleWalkMode()
{
	SetWalkToggle(!bIsWalkToggle);
}
void UNF_OptionsViewModel::SetCrouchToggle(bool bEnabled)
{
	if (!bInitialized) return;
	if (UNF_KeyBindingSubsystem* Subsystem = KeyBindingSubsystem.Get()) Subsystem->SetCrouchToggleEnabled(bEnabled);
	RefreshInputMode();
}
void UNF_OptionsViewModel::ToggleCrouchMode()
{
	SetCrouchToggle(!bIsCrouchToggle);
}
void UNF_OptionsViewModel::ResetInputModes()
{
	if (!bInitialized) return;
	if (UNF_KeyBindingSubsystem* Subsystem = KeyBindingSubsystem.Get()) Subsystem->ResetInputModes();
	RefreshInputMode();
}
void UNF_OptionsViewModel::ShutdownKeyBindings()
{
	SetWaitingBinding(NAME_None);
	if (UNF_KeyBindingSubsystem* Subsystem = KeyBindingSubsystem.Get())
	{
		Subsystem->OnKeyBindingsChanged.Remove(KeyBindingsChangedHandle);
		Subsystem->OnInputModeChanged.Remove(InputModeChangedHandle);
	}
	KeyBindingsChangedHandle.Reset();
	InputModeChangedHandle.Reset();
	KeyBindingSubsystem.Reset();
}
void UNF_OptionsViewModel::RefreshKeyBindings()
{
	const UNF_KeyBindingSubsystem* Subsystem = KeyBindingSubsystem.Get();
	if (!Subsystem) return;
	for (UNF_KeyBindingEntryViewModel* Entry : KeyBindings)
	{
		FNF_KeyBindingInfo Info;
		if (Entry && Subsystem->GetBinding(Entry->GetBindingId(), Info)) Entry->Refresh(Info.CurrentKey, Info.bIsDefault);
	}
}
void UNF_OptionsViewModel::SetWaitingBinding(FName BindingId)
{
	WaitingBindingId = BindingId;
	for (UNF_KeyBindingEntryViewModel* Entry : KeyBindings)
	{
		if (Entry) Entry->SetIsWaitingForKey(!BindingId.IsNone() && Entry->GetBindingId() == BindingId);
	}
	UE_MVVM_SET_PROPERTY_VALUE(bIsWaitingForKey, !BindingId.IsNone());
}
void UNF_OptionsViewModel::BeginKeyRebind(FName BindingId)
{
	if (!bInitialized || !KeyBindingSubsystem.IsValid()) return;
	FNF_KeyBindingInfo Info;
	if (!KeyBindingSubsystem->GetBinding(BindingId, Info)) return;
	SetWaitingBinding(BindingId);
	UE_MVVM_SET_PROPERTY_VALUE(KeyBindingStatus, FText::FromString(FString::Printf(TEXT("'%s'에 사용할 키를 누르세요. (Esc: 취소)"), *Info.DisplayName.ToString())));
	OnKeyCaptureStarted.Broadcast();
}
void UNF_OptionsViewModel::CancelKeyRebind()
{
	if (WaitingBindingId.IsNone()) return;
	SetWaitingBinding(NAME_None);
	UE_MVVM_SET_PROPERTY_VALUE(KeyBindingStatus, FText::FromString(TEXT("키 변경을 취소했습니다.")));
}
void UNF_OptionsViewModel::HandleCapturedKey(FKey Key)
{
	UNF_KeyBindingSubsystem* Subsystem = KeyBindingSubsystem.Get();
	if (WaitingBindingId.IsNone() || !Subsystem) return;
	if (Key == EKeys::Escape)
	{
		CancelKeyRebind();
		return;
	}
	const FName BindingId = WaitingBindingId;
	FText Message;
	const ENF_KeyRebindResult Result = Subsystem->RebindKey(BindingId, Key, Message);
	// 지정 불가 키면 대기 상태를 유지해 다른 키를 다시 누를 수 있게 한다.
	if (Result != ENF_KeyRebindResult::InvalidKey && Result != ENF_KeyRebindResult::ReservedKey)
	{
		SetWaitingBinding(NAME_None);
	}
	if (!Message.IsEmpty()) UE_MVVM_SET_PROPERTY_VALUE(KeyBindingStatus, Message);
}
void UNF_OptionsViewModel::ResetKeyBinding(FName BindingId)
{
	UNF_KeyBindingSubsystem* Subsystem = KeyBindingSubsystem.Get();
	if (!bInitialized || !Subsystem) return;
	SetWaitingBinding(NAME_None);
	Subsystem->ResetBinding(BindingId);
	FNF_KeyBindingInfo Info;
	if (Subsystem->GetBinding(BindingId, Info))
	{
		UE_MVVM_SET_PROPERTY_VALUE(KeyBindingStatus, FText::FromString(FString::Printf(TEXT("'%s'을(를) 기본 키로 되돌렸습니다."), *Info.DisplayName.ToString())));
	}
}
void UNF_OptionsViewModel::ResetAllKeyBindings()
{
	UNF_KeyBindingSubsystem* Subsystem = KeyBindingSubsystem.Get();
	if (!bInitialized || !Subsystem) return;
	SetWaitingBinding(NAME_None);
	Subsystem->ResetAllBindings();
	UE_MVVM_SET_PROPERTY_VALUE(KeyBindingStatus, FText::FromString(TEXT("모든 키를 기본값으로 되돌렸습니다.")));
}
#pragma endregion

#pragma region Tab
void UNF_OptionsViewModel::SelectDisplayTab() { SelectTab(0); }
void UNF_OptionsViewModel::SelectControlsTab() { SelectTab(1); }
void UNF_OptionsViewModel::SelectSoundTab() { SelectTab(2); }
void UNF_OptionsViewModel::SelectCrosshairTab() { SelectTab(3); }
void UNF_OptionsViewModel::SelectTab(int32 TabIndex)
{
	if (!bInitialized || SelectedTabIndex == TabIndex) return;
	// 키 입력 대기 중에 탭을 바꾸면 보이지 않는 탭에서 키가 소비되므로 먼저 취소한다.
	CancelKeyRebind();
	SetSelectedTab(TabIndex);
}
void UNF_OptionsViewModel::SetSelectedTab(int32 TabIndex)
{
	UE_MVVM_SET_PROPERTY_VALUE(SelectedTabIndex, TabIndex);
	UE_MVVM_SET_PROPERTY_VALUE(bCanSelectDisplayTab, TabIndex != 0);
	UE_MVVM_SET_PROPERTY_VALUE(bCanSelectControlsTab, TabIndex != 1);
	UE_MVVM_SET_PROPERTY_VALUE(bCanSelectSoundTab, TabIndex != 2);
	UE_MVVM_SET_PROPERTY_VALUE(bCanSelectCrosshairTab, TabIndex != 3);
}
#pragma endregion

#pragma region Crosshair
void UNF_OptionsViewModel::InitializeCrosshair(ULocalPlayer* InLocalPlayer)
{
	UNF_CrosshairSettingsSubsystem* Subsystem = InLocalPlayer ? InLocalPlayer->GetSubsystem<UNF_CrosshairSettingsSubsystem>() : nullptr;
	CrosshairSettings = Subsystem;
	if (Subsystem)
	{
		CrosshairChangedHandle = Subsystem->OnCrosshairPresetChanged.AddUObject(this, &ThisClass::RefreshCrosshair);
	}
	RefreshCrosshair();
}
void UNF_OptionsViewModel::ShutdownCrosshair()
{
	if (UNF_CrosshairSettingsSubsystem* Subsystem = CrosshairSettings.Get())
	{
		Subsystem->OnCrosshairPresetChanged.Remove(CrosshairChangedHandle);
	}
	CrosshairChangedHandle.Reset();
	CrosshairSettings.Reset();
}
void UNF_OptionsViewModel::RefreshCrosshair()
{
	const UNF_CrosshairSettingsSubsystem* Subsystem = CrosshairSettings.Get();
	const int32 Index = Subsystem ? Subsystem->GetSelectedPresetIndex() : INDEX_NONE;
	const TArray<FNF_CrosshairPreset> Presets = Subsystem ? Subsystem->GetPresets() : TArray<FNF_CrosshairPreset>();
	UE_MVVM_SET_PROPERTY_VALUE(CrosshairPresetIndex, Index);
	UE_MVVM_SET_PROPERTY_VALUE(CrosshairPresetName, Presets.IsValidIndex(Index) ? Presets[Index].DisplayName : FText::GetEmpty());
}
void UNF_OptionsViewModel::SelectCrosshairPreset(int32 Index)
{
	if (!bInitialized) return;
	// 선택이 바뀌면 서브시스템 알림으로 RefreshCrosshair가 불린다.
	if (UNF_CrosshairSettingsSubsystem* Subsystem = CrosshairSettings.Get()) Subsystem->SelectPresetByIndex(Index);
}
void UNF_OptionsViewModel::ResetCrosshair()
{
	if (!bInitialized) return;
	if (UNF_CrosshairSettingsSubsystem* Subsystem = CrosshairSettings.Get()) Subsystem->ResetToDefault();
}
#pragma endregion
