#include "UI/Widget/NF_OptionsWidget.h"
#include "UI/ViewModel/Settings/NF_OptionsViewModel.h"
#include "UI/SubSystem/NF_UIManagerSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "INotifyFieldValueChanged.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"
#include "InputCoreTypes.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

void UNF_OptionsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	if (Btn_SoundTab) Btn_SoundTab->OnClicked.AddDynamic(this, &ThisClass::HandleSoundTabClicked);
	if (Btn_CloseOption) Btn_CloseOption->OnClicked.AddDynamic(this, &ThisClass::HandleCloseClicked);
}
void UNF_OptionsWidget::HandleSoundTabClicked()
{
	if (OptionsViewModel) OptionsViewModel->SelectSoundTab();
}
void UNF_OptionsWidget::HandleCloseClicked()
{
	Close();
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
	RefreshTabVisuals();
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
