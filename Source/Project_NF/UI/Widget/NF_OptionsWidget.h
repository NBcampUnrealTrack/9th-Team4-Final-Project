#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_OptionsWidget.generated.h"

class UNF_OptionsViewModel;
class UButton;
class UTextBlock;
class UWidget;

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
private:
	/** SelectedTabIndex에 맞춰 탭 글자색과 강조선을 바꾼다. */
	void RefreshTabVisuals();
	UFUNCTION() void HandleSoundTabClicked();
	UFUNCTION() void HandleCloseClicked();
	UPROPERTY(Transient) TObjectPtr<UNF_OptionsViewModel> OptionsViewModel;
};
