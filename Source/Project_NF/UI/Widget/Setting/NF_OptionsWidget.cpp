#include "NF_OptionsWidget.h"
#include "UI/ViewModel/Settings/NF_OptionsViewModel.h"
#include "UI/System/NF_UIManagerSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "INotifyFieldValueChanged.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"
#include "InputCoreTypes.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/ButtonSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/BorderSlot.h"
#include "Components/UniformGridPanel.h"
#include "Blueprint/WidgetTree.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Core/Settings/Crosshair/NF_CrosshairSettingsSubsystem.h"
#include "Core/Settings/Sensitivity/NF_SensitivitySettingsSubsystem.h"
#include "Components/Slider.h"
#include "Components/ComboBoxString.h"
#include "Components/ScaleBox.h"

namespace NFOptionsCrosshair
{
	/**
	 * 크로스헤어 WBP의 ScaleBox는 HUD에서 해상도와 상관없이 같은 픽셀 크기로 보이도록 화면 배율(DPI)을 무시한다.
	 * 옵션창 아이콘/미리보기는 버튼과 함께 줄어들어야 하므로 이 사본에서만 배율을 따르게 한다.
	 */
	void FollowDPIScale(UUserWidget* CrosshairWidget)
	{
		if (!CrosshairWidget || !CrosshairWidget->WidgetTree) return;
		CrosshairWidget->WidgetTree->ForEachWidget([](UWidget* Widget)
		{
			if (UScaleBox* ScaleBox = Cast<UScaleBox>(Widget)) ScaleBox->SetIgnoreInheritedScale(false);
		});
	}
}
void UNF_OptionsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	if (Btn_SoundTab) Btn_SoundTab->OnClicked.AddDynamic(this, &ThisClass::HandleSoundTabClicked);
	if (Btn_CloseOption) Btn_CloseOption->OnClicked.AddDynamic(this, &ThisClass::HandleCloseClicked);
	if (Btn_QuitGame) Btn_QuitGame->OnClicked.AddDynamic(this, &ThisClass::HandleQuitGameClicked);
	if (Btn_CrosshairTab) Btn_CrosshairTab->OnClicked.AddDynamic(this, &ThisClass::HandleCrosshairTabClicked);
	if (Btn_CrosshairReset) Btn_CrosshairReset->OnClicked.AddDynamic(this, &ThisClass::HandleCrosshairResetClicked);
	if (CrosshairPresetButtonTemplate) CrosshairPresetButtonTemplate->SetVisibility(ESlateVisibility::Collapsed);

	if (Slider_MouseSensitivity)
	{
		Slider_MouseSensitivity->OnValueChanged.AddDynamic(this, &ThisClass::HandleMouseSensitivityChanged);
		Slider_MouseSensitivity->OnMouseCaptureEnd.AddDynamic(this, &ThisClass::HandleSensitivityCaptureEnd);
		Slider_MouseSensitivity->OnControllerCaptureEnd.AddDynamic(this, &ThisClass::HandleSensitivityCaptureEnd);
	}
	if (Slider_ZoomSensitivity)
	{
		Slider_ZoomSensitivity->OnValueChanged.AddDynamic(this, &ThisClass::HandleZoomSensitivityChanged);
		Slider_ZoomSensitivity->OnMouseCaptureEnd.AddDynamic(this, &ThisClass::HandleSensitivityCaptureEnd);
		Slider_ZoomSensitivity->OnControllerCaptureEnd.AddDynamic(this, &ThisClass::HandleSensitivityCaptureEnd);
	}
	if (Btn_SensitivityReset) Btn_SensitivityReset->OnClicked.AddDynamic(this, &ThisClass::HandleSensitivityResetClicked);
	if (Combo_GraphicsQuality) Combo_GraphicsQuality->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleGraphicsQualitySelected);
}
void UNF_OptionsWidget::RefreshGraphicsQualityWidgets()
{
	if (!OptionsViewModel) return;
	if (Combo_GraphicsQuality)
	{
		// 코드에서 항목/선택을 바꿀 때 OnSelectionChanged가 다시 적용을 부르지 않게 막는다.
		TGuardValue<bool> Guard(bSyncingGraphicsQuality, true);
		if (Combo_GraphicsQuality->GetOptionCount() != OptionsViewModel->GraphicsQualityOptions.Num())
		{
			Combo_GraphicsQuality->ClearOptions();
			for (const FString& Option : OptionsViewModel->GraphicsQualityOptions) Combo_GraphicsQuality->AddOption(Option);
		}
		if (OptionsViewModel->GraphicsQualityIndex == INDEX_NONE) Combo_GraphicsQuality->ClearSelection();
		else Combo_GraphicsQuality->SetSelectedIndex(OptionsViewModel->GraphicsQualityIndex);
	}
	if (Text_GraphicsQualityStatus) Text_GraphicsQualityStatus->SetText(OptionsViewModel->GraphicsQualityStatus);
}
void UNF_OptionsWidget::HandleGraphicsQualitySelected(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (bSyncingGraphicsQuality || SelectionType == ESelectInfo::Direct || !OptionsViewModel || !Combo_GraphicsQuality) return;
	OptionsViewModel->SelectGraphicsQuality(Combo_GraphicsQuality->FindOptionIndex(SelectedItem));
	// 적용이 막혔을 때(해상도 확인 대기 중) 값 변경 알림이 없을 수 있으니 실제 값으로 다시 맞춘다.
	RefreshGraphicsQualityWidgets();
}
void UNF_OptionsWidget::RefreshSensitivityWidgets()
{
	const UNF_SensitivitySettingsSubsystem* Settings = UNF_SensitivitySettingsSubsystem::Get(GetOwningLocalPlayer());
	if (!Settings) return;

	FNumberFormattingOptions Format;
	Format.MinimumFractionalDigits = SensitivityFractionDigits;
	Format.MaximumFractionalDigits = SensitivityFractionDigits;

	const float Mouse = Settings->GetDisplayedMouseSensitivity();
	if (Slider_MouseSensitivity)
	{
		Slider_MouseSensitivity->SetMinValue(Settings->GetMinMouseSensitivity());
		Slider_MouseSensitivity->SetMaxValue(Settings->GetMaxMouseSensitivity());
		Slider_MouseSensitivity->SetStepSize(MouseSensitivityStep);
		Slider_MouseSensitivity->SetValue(Mouse);
	}
	if (Text_MouseSensitivityValue) Text_MouseSensitivityValue->SetText(FText::AsNumber(Mouse, &Format));

	const float Zoom = Settings->GetDisplayedZoomSensitivity();
	if (Slider_ZoomSensitivity)
	{
		Slider_ZoomSensitivity->SetMinValue(Settings->GetMinZoomSensitivity());
		Slider_ZoomSensitivity->SetMaxValue(Settings->GetMaxZoomSensitivity());
		Slider_ZoomSensitivity->SetStepSize(ZoomSensitivityStep);
		Slider_ZoomSensitivity->SetValue(Zoom);
	}
	if (Text_ZoomSensitivityValue) Text_ZoomSensitivityValue->SetText(FText::AsNumber(Zoom, &Format));
}
void UNF_OptionsWidget::HandleMouseSensitivityChanged(float Value)
{
	// 드래그 중에는 값만 바로 적용하고, 저장은 드래그가 끝날 때 한 번 한다.
	if (UNF_SensitivitySettingsSubsystem* Settings = UNF_SensitivitySettingsSubsystem::Get(GetOwningLocalPlayer()))
	{
		Settings->SetMouseSensitivity(Value, false);
	}
}
void UNF_OptionsWidget::HandleZoomSensitivityChanged(float Value)
{
	if (UNF_SensitivitySettingsSubsystem* Settings = UNF_SensitivitySettingsSubsystem::Get(GetOwningLocalPlayer()))
	{
		Settings->SetZoomSensitivity(Value, false);
	}
}
void UNF_OptionsWidget::HandleSensitivityCaptureEnd()
{
	if (UNF_SensitivitySettingsSubsystem* Settings = UNF_SensitivitySettingsSubsystem::Get(GetOwningLocalPlayer()))
	{
		Settings->SaveIfDirty();
	}
}
void UNF_OptionsWidget::HandleSensitivityResetClicked()
{
	if (UNF_SensitivitySettingsSubsystem* Settings = UNF_SensitivitySettingsSubsystem::Get(GetOwningLocalPlayer()))
	{
		Settings->ResetToDefault();
	}
}
void UNF_OptionsWidget::HandleCrosshairTabClicked()
{
	if (OptionsViewModel) OptionsViewModel->SelectCrosshairTab();
}
void UNF_OptionsWidget::HandleCrosshairResetClicked()
{
	if (OptionsViewModel) OptionsViewModel->ResetCrosshair();
}
void UNF_OptionsWidget::HandleCrosshairPresetClicked(int32 Index)
{
	if (OptionsViewModel) OptionsViewModel->SelectCrosshairPreset(Index);
}
void UNF_OptionsWidget::BuildCrosshairPresets()
{
	if (!CrosshairPresetList || CrosshairPresetButtons.Num() > 0) return;
	const UNF_CrosshairSettingsSubsystem* Settings = UNF_CrosshairSettingsSubsystem::Get(GetOwningLocalPlayer());
	if (!Settings) return;

	CrosshairPresetList->ClearChildren();
	const TArray<FNF_CrosshairPreset> Presets = Settings->GetPresets();
	const int32 Columns = FMath::Max(1, CrosshairPresetColumns);
	for (int32 Index = 0; Index < Presets.Num(); ++Index)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		if (CrosshairPresetButtonTemplate) Button->SetStyle(CrosshairPresetButtonTemplate->GetStyle());
		Button->SetToolTipText(Presets[Index].DisplayName);

		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(CrosshairPresetButtonSize.X);
		Box->SetHeightOverride(CrosshairPresetButtonSize.Y);
		Box->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (const TSubclassOf<UUserWidget> IconClass = UNF_CrosshairSettingsSubsystem::LoadPresetClass(Presets[Index]))
		{
			if (UUserWidget* Icon = CreateWidget<UUserWidget>(this, IconClass))
			{
				NFOptionsCrosshair::FollowDPIScale(Icon);
				Icon->SetRenderScale(FVector2D(CrosshairPresetIconScale));
				Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
				if (USizeBoxSlot* IconSlot = Cast<USizeBoxSlot>(Box->AddChild(Icon)))
				{
					IconSlot->SetHorizontalAlignment(HAlign_Fill);
					IconSlot->SetVerticalAlignment(VAlign_Fill);
				}
			}
		}
		if (UButtonSlot* BoxSlot = Cast<UButtonSlot>(Button->AddChild(Box)))
		{
			BoxSlot->SetHorizontalAlignment(HAlign_Center);
			BoxSlot->SetVerticalAlignment(VAlign_Center);
		}

		if (UUniformGridPanel* Grid = Cast<UUniformGridPanel>(CrosshairPresetList))
		{
			Grid->AddChildToUniformGrid(Button, Index / Columns, Index % Columns);
		}
		else
		{
			CrosshairPresetList->AddChild(Button);
		}

		UNF_OptionsCrosshairPresetClickHandler* Handler = NewObject<UNF_OptionsCrosshairPresetClickHandler>(this);
		Handler->Index = Index;
		Handler->Owner = this;
		Button->OnClicked.AddDynamic(Handler, &UNF_OptionsCrosshairPresetClickHandler::HandleClicked);
		CrosshairPresetButtons.Add(Button);
		CrosshairPresetClickHandlers.Add(Handler);
	}
}
void UNF_OptionsWidget::RefreshCrosshairSelection()
{
	const int32 Selected = OptionsViewModel ? OptionsViewModel->CrosshairPresetIndex : INDEX_NONE;
	for (int32 Index = 0; Index < CrosshairPresetButtons.Num(); ++Index)
	{
		if (UButton* Button = CrosshairPresetButtons[Index])
		{
			Button->SetBackgroundColor(Index == Selected ? CrosshairPresetSelectedTint : CrosshairPresetNormalTint);
		}
	}
	if (Text_CrosshairPresetName && OptionsViewModel) Text_CrosshairPresetName->SetText(OptionsViewModel->CrosshairPresetName);

	if (!CrosshairPreview || Selected == CrosshairPreviewIndex) return;
	CrosshairPreviewIndex = Selected;
	CrosshairPreview->ClearChildren();
	CrosshairPreviewWidget = nullptr;

	const UNF_CrosshairSettingsSubsystem* Settings = UNF_CrosshairSettingsSubsystem::Get(GetOwningLocalPlayer());
	const TArray<FNF_CrosshairPreset> Presets = Settings ? Settings->GetPresets() : TArray<FNF_CrosshairPreset>();
	if (!Presets.IsValidIndex(Selected)) return;
	const TSubclassOf<UUserWidget> PreviewClass = UNF_CrosshairSettingsSubsystem::LoadPresetClass(Presets[Selected]);
	if (!PreviewClass) return;

	CrosshairPreviewWidget = CreateWidget<UUserWidget>(this, PreviewClass);
	if (!CrosshairPreviewWidget) return;
	NFOptionsCrosshair::FollowDPIScale(CrosshairPreviewWidget);
	CrosshairPreviewWidget->SetRenderScale(FVector2D(CrosshairPreviewScale));
	CrosshairPreviewWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	UPanelSlot* PreviewSlot = CrosshairPreview->AddChild(CrosshairPreviewWidget);
	if (USizeBoxSlot* SizeSlot = Cast<USizeBoxSlot>(PreviewSlot))
	{
		SizeSlot->SetHorizontalAlignment(HAlign_Fill);
		SizeSlot->SetVerticalAlignment(VAlign_Fill);
	}
	else if (UBorderSlot* BorderSlot = Cast<UBorderSlot>(PreviewSlot))
	{
		BorderSlot->SetHorizontalAlignment(HAlign_Fill);
		BorderSlot->SetVerticalAlignment(VAlign_Fill);
	}
}
void UNF_OptionsWidget::HandleSoundTabClicked()
{
	if (OptionsViewModel) OptionsViewModel->SelectSoundTab();
}
void UNF_OptionsWidget::HandleCloseClicked()
{
	Close();
}
void UNF_OptionsWidget::HandleQuitGameClicked()
{
	// 게임(클라이언트 프로세스)을 종료한다. 매치 중이면 서버에서는 접속 끊김으로 처리된다.
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
void UNF_OptionsWidget::RefreshTabVisuals()
{
	const int32 Selected = OptionsViewModel ? OptionsViewModel->SelectedTabIndex : 0;
	auto Apply = [this, Selected](UTextBlock* Text, UWidget* Accent, int32 Index)
	{
		const bool bSelected = Selected == Index;
		if (Text) Text->SetColorAndOpacity(FSlateColor(bSelected ? SelectedTabTextColor : NormalTabTextColor));
		// Hidden: 자리는 유지해 탭 글자가 위아래로 흔들리지 않게 한다.
		if (Accent) Accent->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	};
	Apply(MonitorText, Img_TabAccent_Display, 0);
	Apply(KeyBindingText, Img_TabAccent_Key, 1);
	Apply(Text_SoundTab, Img_TabAccent_Sound, 2);
	Apply(Text_CrosshairTab, Img_TabAccent_Crosshair, 3);
}
void UNF_OptionsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (!OptionsViewModel) OptionsViewModel = NewObject<UNF_OptionsViewModel>(this);
	OptionsViewModel->Initialize(GetWorld(), GetOwningLocalPlayer());
	OptionsViewModel->OnKeyCaptureStarted.RemoveAll(this);
	// 키 입력 대기 중에는 이 위젯이 키보드 입력을 받아야 하므로 포커스를 가져온다.
	OptionsViewModel->OnKeyCaptureStarted.AddWeakLambda(this, [this]() { SetKeyboardFocus(); });
	OptionsViewModel->RemoveAllFieldValueChangedDelegates(this);
	OptionsViewModel->AddFieldValueChangedDelegate(UNF_OptionsViewModel::FFieldNotificationClassDescriptor::SelectedTabIndex,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateWeakLambda(this,
			[this](UObject*, UE::FieldNotification::FFieldId) { RefreshTabVisuals(); }));
	OptionsViewModel->AddFieldValueChangedDelegate(UNF_OptionsViewModel::FFieldNotificationClassDescriptor::CrosshairPresetIndex,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateWeakLambda(this,
			[this](UObject*, UE::FieldNotification::FFieldId) { RefreshCrosshairSelection(); }));
	OptionsViewModel->AddFieldValueChangedDelegate(UNF_OptionsViewModel::FFieldNotificationClassDescriptor::GraphicsQualityIndex,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateWeakLambda(this,
			[this](UObject*, UE::FieldNotification::FFieldId) { RefreshGraphicsQualityWidgets(); }));
	OptionsViewModel->AddFieldValueChangedDelegate(UNF_OptionsViewModel::FFieldNotificationClassDescriptor::GraphicsQualityStatus,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateWeakLambda(this,
			[this](UObject*, UE::FieldNotification::FFieldId) { RefreshGraphicsQualityWidgets(); }));
	RefreshGraphicsQualityWidgets();
	RefreshTabVisuals();
	BuildCrosshairPresets();
	// 다시 열 때도 미리보기를 새로 만든다.
	CrosshairPreviewIndex = INDEX_NONE;
	RefreshCrosshairSelection();
	if (UNF_SensitivitySettingsSubsystem* Sensitivity = UNF_SensitivitySettingsSubsystem::Get(GetOwningLocalPlayer()))
	{
		Sensitivity->OnSensitivityChanged.Remove(SensitivityChangedHandle);
		SensitivityChangedHandle = Sensitivity->OnSensitivityChanged.AddWeakLambda(this, [this]() { RefreshSensitivityWidgets(); });
	}
	RefreshSensitivityWidgets();
	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this);
	TScriptInterface<INotifyFieldValueChanged> Source;
	Source.SetObject(OptionsViewModel);
	Source.SetInterface(Cast<INotifyFieldValueChanged>(OptionsViewModel));
	if (!View || !View->SetViewModel(ViewModelName, Source))
	{
		UE_LOG(LogTemp, Error, TEXT("Options WBP %s requires a Manual NF_OptionsViewModel source named %s."), *GetName(), *ViewModelName.ToString());
	}
	OnOptionsViewModelReady();
}
void UNF_OptionsWidget::NativeDestruct()
{
	if (UNF_SensitivitySettingsSubsystem* Sensitivity = UNF_SensitivitySettingsSubsystem::Get(GetOwningLocalPlayer()))
	{
		Sensitivity->OnSensitivityChanged.Remove(SensitivityChangedHandle);
		// 드래그 도중 창이 닫혀도 바꾼 값이 남도록 저장한다.
		Sensitivity->SaveIfDirty();
	}
	SensitivityChangedHandle.Reset();
	if (OptionsViewModel)
	{
		OptionsViewModel->OnKeyCaptureStarted.RemoveAll(this);
		OptionsViewModel->RemoveAllFieldValueChangedDelegates(this);
		OptionsViewModel->Shutdown();
	}
	if (UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this))
	{
		View->SetViewModel(ViewModelName, TScriptInterface<INotifyFieldValueChanged>());
	}
	Super::NativeDestruct();
}
void UNF_OptionsWidget::Close()
{
	if (auto* Player = GetOwningLocalPlayer())
	{
		if (auto* UI = Player->GetSubsystem<UNF_UIManagerSubsystem>())
		{
			if (UI->RemoveWidget(this)) return;
		}
	}
	RemoveFromParent();
}
FReply UNF_OptionsWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// 키 바인딩 입력 대기 중이면 어떤 키든 바인딩용으로 소비한다. (Esc는 취소)
	if (OptionsViewModel && OptionsViewModel->IsWaitingForKey())
	{
		OptionsViewModel->HandleCapturedKey(Event.GetKey());
		return FReply::Handled();
	}
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::F10)
	{
		Close(); return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
