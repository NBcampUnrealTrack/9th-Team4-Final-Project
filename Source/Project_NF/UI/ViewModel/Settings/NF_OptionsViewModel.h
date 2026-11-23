#pragma once
#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "Engine/TimerHandle.h"
#include "InputCoreTypes.h"
#include "NF_OptionsViewModel.generated.h"

class ULocalPlayer;
class UNF_KeyBindingEntryViewModel;
class UNF_KeyBindingSubsystem;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_OptionsViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()
public:
	void Initialize(UWorld* InWorld, ULocalPlayer* InLocalPlayer = nullptr);
	void Shutdown();
	virtual UWorld* GetWorld() const override;

#pragma region Tab
	/** 0: 화면·소리 탭 */
	UFUNCTION(BlueprintCallable, Category="NF|Options|Tab") void SelectDisplayTab();
	/** 1: 조작(키 설정) 탭 */
	UFUNCTION(BlueprintCallable, Category="NF|Options|Tab") void SelectControlsTab();
	/** WidgetSwitcher.ActiveWidgetIndex에 바인딩. 0: 화면·소리, 1: 조작 */
	UPROPERTY(BlueprintReadOnly, FieldNotify) int32 SelectedTabIndex = 0;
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
private:
	void RefreshDisplay();
	void RefreshFrameRateLimit();
	void UpdateAvailability();
	void SelectTab(int32 TabIndex);
	void InitializeKeyBindings(ULocalPlayer* InLocalPlayer);
	void ShutdownKeyBindings();
	void RefreshKeyBindings();
	void SetWaitingBinding(FName BindingId);
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<UNF_KeyBindingSubsystem> KeyBindingSubsystem;
	FDelegateHandle KeyBindingsChangedHandle;
	FName WaitingBindingId;
	TArray<float> FrameRateChoices;
	FTimerHandle RevertTimer;
	bool bInitialized = false;
};
