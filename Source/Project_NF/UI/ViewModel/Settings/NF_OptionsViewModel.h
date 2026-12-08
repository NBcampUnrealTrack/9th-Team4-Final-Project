#pragma once
#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "Engine/TimerHandle.h"
#include "InputCoreTypes.h"
#include "NF_OptionsViewModel.generated.h"

class ULocalPlayer;
class UNF_KeyBindingEntryViewModel;
class UNF_KeyBindingSubsystem;
class UNF_CrosshairSettingsSubsystem;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_OptionsViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()
public:
	void Initialize(UWorld* InWorld, ULocalPlayer* InLocalPlayer = nullptr);
	void Shutdown();
	virtual UWorld* GetWorld() const override;

#pragma region Tab
	/** 0: 화면 탭 */
	UFUNCTION(BlueprintCallable, Category="NF|Options|Tab") void SelectDisplayTab();
	/** 1: 조작(키 설정) 탭 */
	UFUNCTION(BlueprintCallable, Category="NF|Options|Tab") void SelectControlsTab();
	/** 2: 소리 탭 */
	UFUNCTION(BlueprintCallable, Category="NF|Options|Tab") void SelectSoundTab();
	/** WidgetSwitcher.ActiveWidgetIndex에 바인딩. 0: 화면, 1: 조작, 2: 소리, 3: 크로스헤어 */
	UPROPERTY(BlueprintReadOnly, FieldNotify) int32 SelectedTabIndex = 0;
	/** 화면·소리 탭 버튼 IsEnabled에 바인딩. 현재 탭이 0이 아니면 true (선택된 탭은 비활성 = 눌린 모양) */
	UPROPERTY(BlueprintReadOnly, FieldNotify) bool bCanSelectDisplayTab = false;
	/** 조작 탭 버튼 IsEnabled에 바인딩. 현재 탭이 1이 아니면 true */
	UPROPERTY(BlueprintReadOnly, FieldNotify) bool bCanSelectControlsTab = true;
	/** 소리 탭 버튼 IsEnabled에 바인딩. 현재 탭이 2가 아니면 true */
	UPROPERTY(BlueprintReadOnly, FieldNotify) bool bCanSelectSoundTab = true;
	/** 3: 크로스헤어 탭 */
	UFUNCTION(BlueprintCallable, Category="NF|Options|Tab") void SelectCrosshairTab();
	UPROPERTY(BlueprintReadOnly, FieldNotify) bool bCanSelectCrosshairTab = true;
#pragma endregion

#pragma region Crosshair
	/** 크로스헤어 프리셋 선택 (NF_CrosshairSettingsSubsystem 목록 순서). 바로 저장·적용된다. */
	UFUNCTION(BlueprintCallable, Category="NF|Options|Crosshair") void SelectCrosshairPreset(int32 Index);
	UFUNCTION(BlueprintCallable, Category="NF|Options|Crosshair") void ResetCrosshair();
	/** 현재 선택된 프리셋 위치. 선택 버튼 강조·미리보기 갱신에 쓴다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify) int32 CrosshairPresetIndex = INDEX_NONE;
	/** 현재 선택된 프리셋 이름 ("기본", "X자" ...) */
	UPROPERTY(BlueprintReadOnly, FieldNotify) FText CrosshairPresetName;
#pragma endregion

#pragma region KeyBinding
	/** 해당 동작을 키 입력 대기 상태로 전환. 다음 키 입력은 HandleCapturedKey로 전달된다. */
	UFUNCTION(BlueprintCallable, Category="NF|Options|KeyBinding") void BeginKeyRebind(FName BindingId);
	UFUNCTION(BlueprintCallable, Category="NF|Options|KeyBinding") void CancelKeyRebind();
	UFUNCTION(BlueprintCallable, Category="NF|Options|KeyBinding") void ResetKeyBinding(FName BindingId);
	/** 모든 키를 기본값으로 */
	UFUNCTION(BlueprintCallable, Category="NF|Options|KeyBinding") void ResetAllKeyBindings();
	/** 입력 대기 중 눌린 키를 적용. 위젯의 키 입력 처리에서 호출한다. */
	UFUNCTION(BlueprintCallable, Category="NF|Options|KeyBinding") void HandleCapturedKey(FKey Key);
	UFUNCTION(BlueprintPure, Category="NF|Options|KeyBinding") bool IsWaitingForKey() const { return bIsWaitingForKey; }

	/** 키 바인딩 한 줄씩의 ViewModel. WBP에서 행 위젯을 만들어 각 원소를 연결한다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify) TArray<TObjectPtr<UNF_KeyBindingEntryViewModel>> KeyBindings;
	UPROPERTY(BlueprintReadOnly, FieldNotify) bool bIsWaitingForKey = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify) FText KeyBindingStatus;

	/** 줌 입력 방식. true: 한 번 누르면 유지(토글), false: 누르고 있는 동안만(홀드). CheckBox.IsChecked에 바인딩 */
	UPROPERTY(BlueprintReadOnly, FieldNotify) bool bIsZoomToggle = false;
	/** 현재 줌 방식 표시 텍스트 ("한 번 누르기" / "누르고 있기") */
	UPROPERTY(BlueprintReadOnly, FieldNotify) FText ZoomModeText;
	/** CheckBox.OnCheckStateChanged에 바인딩 */
	UFUNCTION(BlueprintCallable, Category="NF|Options|InputMode") void SetZoomToggle(bool bEnabled);
	/** 버튼 하나로 전환할 때 OnClicked에 바인딩 */
	UFUNCTION(BlueprintCallable, Category="NF|Options|InputMode") void ToggleZoomMode();

	/** 달리기 입력 방식. true: 한 번 누르기, false: 누르고 있기 (기본) */
	UPROPERTY(BlueprintReadOnly, FieldNotify) bool bIsSprintToggle = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify) FText SprintModeText;
	UFUNCTION(BlueprintCallable, Category="NF|Options|InputMode") void SetSprintToggle(bool bEnabled);
	UFUNCTION(BlueprintCallable, Category="NF|Options|InputMode") void ToggleSprintMode();

	/** 걷기 입력 방식. true: 한 번 누르기 (기본), false: 누르고 있기 */
	UPROPERTY(BlueprintReadOnly, FieldNotify) bool bIsWalkToggle = true;
	UPROPERTY(BlueprintReadOnly, FieldNotify) FText WalkModeText;
	UFUNCTION(BlueprintCallable, Category="NF|Options|InputMode") void SetWalkToggle(bool bEnabled);
	UFUNCTION(BlueprintCallable, Category="NF|Options|InputMode") void ToggleWalkMode();

	/** 앉기 입력 방식. true: 한 번 누르기 (기본), false: 누르고 있기 */
	UPROPERTY(BlueprintReadOnly, FieldNotify) bool bIsCrouchToggle = true;
	UPROPERTY(BlueprintReadOnly, FieldNotify) FText CrouchModeText;
	UFUNCTION(BlueprintCallable, Category="NF|Options|InputMode") void SetCrouchToggle(bool bEnabled);
	UFUNCTION(BlueprintCallable, Category="NF|Options|InputMode") void ToggleCrouchMode();

	/** 줌·달리기·걷기·앉기 입력 방식을 모두 기본값으로 */
	UFUNCTION(BlueprintCallable, Category="NF|Options|InputMode") void ResetInputModes();

	/** 키 입력 대기 시작/종료 알림 (위젯이 키보드 포커스를 가져가는 용도) */
	FSimpleMulticastDelegate OnKeyCaptureStarted;
#pragma endregion
	UFUNCTION(BlueprintCallable) void ApplyDisplay();
	UFUNCTION(BlueprintCallable) void ConfirmDisplay();
	UFUNCTION(BlueprintCallable) void RevertDisplay();
	UFUNCTION(BlueprintCallable) void ApplyFrameRateLimit();
	UFUNCTION(BlueprintCallable) void SelectResolution(int32 Index);
	UFUNCTION(BlueprintCallable) void SelectWindowMode(int32 Index);
	UFUNCTION(BlueprintCallable) void SelectFrameRate(int32 Index);
	UFUNCTION(BlueprintCallable) void ChangeMaster(float Value);
	UFUNCTION(BlueprintCallable) void ChangeSFX(float Value);
	UFUNCTION(BlueprintCallable) void ChangeBGM(float Value);
	UPROPERTY(BlueprintReadOnly, FieldNotify) TArray<FString> ResolutionOptions;
	UPROPERTY(BlueprintReadOnly, FieldNotify) TArray<FString> WindowModeOptions;
	UPROPERTY(BlueprintReadOnly, FieldNotify) TArray<FString> FrameRateOptions;
	UPROPERTY(BlueprintReadOnly, FieldNotify) int32 ResolutionIndex = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, FieldNotify) int32 WindowModeIndex = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, FieldNotify) int32 FrameRateIndex = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, FieldNotify) float MasterVolume = 1.0f;
	UPROPERTY(BlueprintReadOnly, FieldNotify) float SFXVolume = 1.0f;
	UPROPERTY(BlueprintReadOnly, FieldNotify) float BGMVolume = 1.0f;
	UPROPERTY(BlueprintReadOnly, FieldNotify) bool bDisplayPending = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify) bool bCanApplyFrameRate = false;
	UPROPERTY(BlueprintReadOnly, FieldNotify) FText Status;
	UPROPERTY(BlueprintReadOnly, FieldNotify) FText FrameRateStatus;

	/** 그래픽 품질 콤보박스 항목 ("하", "중", "상") */
	UPROPERTY(BlueprintReadOnly, FieldNotify) TArray<FString> GraphicsQualityOptions;
	/** 현재 그래픽 품질 위치. 0: 하, 1: 중, 2: 상 */
	UPROPERTY(BlueprintReadOnly, FieldNotify) int32 GraphicsQualityIndex = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, FieldNotify) FText GraphicsQualityStatus;
	/** 콤보박스 OnSelectionChanged에 바인딩. 고르는 즉시 적용·저장한다. */
	UFUNCTION(BlueprintCallable, Category="NF|Options|Display") void SelectGraphicsQuality(int32 Index);
private:
	void RefreshGraphicsQuality();
	void RefreshDisplay();
	void RefreshFrameRateLimit();
	void UpdateAvailability();
	void SelectTab(int32 TabIndex);
	void SetSelectedTab(int32 TabIndex);
	void InitializeKeyBindings(ULocalPlayer* InLocalPlayer);
	void ShutdownKeyBindings();
	void RefreshKeyBindings();
	void RefreshInputMode();
	FDelegateHandle InputModeChangedHandle;
	void InitializeCrosshair(ULocalPlayer* InLocalPlayer);
	void ShutdownCrosshair();
	void RefreshCrosshair();
	TWeakObjectPtr<UNF_CrosshairSettingsSubsystem> CrosshairSettings;
	FDelegateHandle CrosshairChangedHandle;
	void SetWaitingBinding(FName BindingId);
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<UNF_KeyBindingSubsystem> KeyBindingSubsystem;
	FDelegateHandle KeyBindingsChangedHandle;
	FName WaitingBindingId;
	TArray<float> FrameRateChoices;
	FTimerHandle RevertTimer;
	bool bInitialized = false;
};
