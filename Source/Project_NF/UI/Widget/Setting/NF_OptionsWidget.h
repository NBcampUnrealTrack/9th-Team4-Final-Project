#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_OptionsWidget.generated.h"

class UNF_OptionsViewModel;
class UButton;
class UTextBlock;
class UWidget;
class UPanelWidget;
class UContentWidget;
class UNF_OptionsCrosshairPresetClickHandler;
class USlider;
class UComboBoxString;

/** Parent of the designer-authored WBP. Does not construct a widget tree. */
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_OptionsWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category="NF|Options") void Close();
	UFUNCTION(BlueprintPure, Category="NF|Options") UNF_OptionsViewModel* GetOptionsViewModel() const { return OptionsViewModel; }
protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	/** Called after the manual MVVM source is assigned. Populate combo options here if needed. */
	UFUNCTION(BlueprintImplementableEvent, Category="NF|Options") void OnOptionsViewModelReady();
	UPROPERTY(EditDefaultsOnly, Category="NF|Options") FName ViewModelName = TEXT("OptionsViewModel");

	/** 선택된 탭 글자색 / 선택되지 않은 탭 글자색 */
	UPROPERTY(EditDefaultsOnly, Category="NF|Options|Tab") FLinearColor SelectedTabTextColor = FLinearColor(0.02f, 0.62f, 0.85f, 1.0f);
	UPROPERTY(EditDefaultsOnly, Category="NF|Options|Tab") FLinearColor NormalTabTextColor = FLinearColor(0.85f, 0.9f, 0.95f, 1.0f);

	// 상단 탭(0: 화면, 1: 키 설정, 2: 소리). WBP의 같은 이름 위젯과 자동으로 연결된다.
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> MonitorText;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> KeyBindingText;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_SoundTab;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UWidget> Img_TabAccent_Display;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UWidget> Img_TabAccent_Key;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UWidget> Img_TabAccent_Sound;
	/** 소리 탭 버튼과 닫기 버튼은 View 이벤트가 없어 C++에서 클릭을 연결한다. */
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> Btn_SoundTab;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> Btn_CloseOption;
	/** 게임 종료 버튼. 누르면 클라이언트를 바로 종료한다. */
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> Btn_QuitGame;

#pragma region Crosshair
	// 3: 크로스헤어 탭
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> Btn_CrosshairTab;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_CrosshairTab;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UWidget> Img_TabAccent_Crosshair;
	/** 프리셋 버튼을 채울 패널. UniformGridPanel이면 CrosshairPresetColumns 열로 나눠 배치한다. */
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UPanelWidget> CrosshairPresetList;
	/** 선택한 크로스헤어를 크게 보여 줄 칸 (SizeBox/Border 등 자식 하나짜리 위젯) */
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UContentWidget> CrosshairPreview;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_CrosshairPresetName;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> Btn_CrosshairReset;
	/** 숨겨 둔 버튼. 있으면 프리셋 버튼이 이 버튼의 스타일을 그대로 쓴다. */
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> CrosshairPresetButtonTemplate;

	UPROPERTY(EditDefaultsOnly, Category="NF|Options|Crosshair") int32 CrosshairPresetColumns = 5;
	UPROPERTY(EditDefaultsOnly, Category="NF|Options|Crosshair") FVector2D CrosshairPresetButtonSize = FVector2D(108.f, 108.f);
	/** 프리셋 버튼 안 크로스헤어 배율 / 미리보기 배율 */
	UPROPERTY(EditDefaultsOnly, Category="NF|Options|Crosshair") float CrosshairPresetIconScale = 1.5f;
	UPROPERTY(EditDefaultsOnly, Category="NF|Options|Crosshair") float CrosshairPreviewScale = 3.f;
	UPROPERTY(EditDefaultsOnly, Category="NF|Options|Crosshair") FLinearColor CrosshairPresetNormalTint = FLinearColor(1.f, 1.f, 1.f, 1.f);
	UPROPERTY(EditDefaultsOnly, Category="NF|Options|Crosshair") FLinearColor CrosshairPresetSelectedTint = FLinearColor(0.2f, 0.85f, 1.f, 1.f);
#pragma endregion

#pragma region GraphicsQuality
	// 화면 탭: 그래픽 품질 하/중/상. 항목 채우기·선택 표시·적용을 C++에서 처리하므로 WBP는 배치만 하면 된다.
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UComboBoxString> Combo_GraphicsQuality;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_GraphicsQualityStatus;
#pragma endregion

#pragma region Sensitivity
	// 크로스헤어 탭 아래쪽: 마우스 감도 / 줌(스나이퍼 줌) 감도. 범위는 NF_SensitivitySettingsSubsystem이 정한다.
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<USlider> Slider_MouseSensitivity;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_MouseSensitivityValue;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<USlider> Slider_ZoomSensitivity;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> Text_ZoomSensitivityValue;
	/** 두 감도를 기본값으로 되돌린다. */
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> Btn_SensitivityReset;

	/** 슬라이더 한 칸 크기 / 값 표시 소수점 자리수 */
	UPROPERTY(EditDefaultsOnly, Category="NF|Options|Sensitivity") float MouseSensitivityStep = 0.05f;
	UPROPERTY(EditDefaultsOnly, Category="NF|Options|Sensitivity") float ZoomSensitivityStep = 0.01f;
	UPROPERTY(EditDefaultsOnly, Category="NF|Options|Sensitivity") int32 SensitivityFractionDigits = 2;
#pragma endregion
private:
	/** SelectedTabIndex에 맞춰 탭 글자색과 강조선을 바꾼다. */
	void RefreshTabVisuals();
	UFUNCTION() void HandleSoundTabClicked();
	UFUNCTION() void HandleCloseClicked();
	UFUNCTION() void HandleQuitGameClicked();
	UFUNCTION() void HandleCrosshairTabClicked();
	UFUNCTION() void HandleCrosshairResetClicked();

	friend class UNF_OptionsCrosshairPresetClickHandler;
	/** 프리셋 버튼을 한 번만 만든다. */
	void BuildCrosshairPresets();
	/** 선택된 버튼 강조, 미리보기, 이름 갱신 */
	void RefreshCrosshairSelection();
	void HandleCrosshairPresetClicked(int32 Index);

	/** 콤보박스 항목/선택과 안내 문구를 ViewModel 값으로 맞춘다. */
	void RefreshGraphicsQualityWidgets();
	UFUNCTION() void HandleGraphicsQualitySelected(FString SelectedItem, ESelectInfo::Type SelectionType);
	bool bSyncingGraphicsQuality = false;

	/** 슬라이더 범위/값과 값 표시를 서브시스템 값으로 맞춘다. */
	void RefreshSensitivityWidgets();
	UFUNCTION() void HandleMouseSensitivityChanged(float Value);
	UFUNCTION() void HandleZoomSensitivityChanged(float Value);
	/** 드래그가 끝나면 ini에 저장한다(드래그 중에는 값만 적용). */
	UFUNCTION() void HandleSensitivityCaptureEnd();
	UFUNCTION() void HandleSensitivityResetClicked();
	FDelegateHandle SensitivityChangedHandle;

	UPROPERTY(Transient) TObjectPtr<UNF_OptionsViewModel> OptionsViewModel;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> CrosshairPresetButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UNF_OptionsCrosshairPresetClickHandler>> CrosshairPresetClickHandlers;
	UPROPERTY(Transient) TObjectPtr<UUserWidget> CrosshairPreviewWidget;
	int32 CrosshairPreviewIndex = INDEX_NONE;
};

/** 프리셋 버튼 OnClicked는 인자가 없어서 버튼마다 몇 번째인지 기억해 두는 작은 객체. */
UCLASS(Transient)
class UNF_OptionsCrosshairPresetClickHandler : public UObject
{
	GENERATED_BODY()
public:
	int32 Index = INDEX_NONE;
	TWeakObjectPtr<UNF_OptionsWidget> Owner;
	UFUNCTION() void HandleClicked() { if (UNF_OptionsWidget* Widget = Owner.Get()) Widget->HandleCrosshairPresetClicked(Index); }
};
