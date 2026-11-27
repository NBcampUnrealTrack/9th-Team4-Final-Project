#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_TrinketCustomizeWidget.generated.h"

class ACameraActor;
class APlayerController;
class ANF_LobbyCameraDirector;
class ANF_TrinketPreviewStage;
class UButton;
class UPanelWidget;
class UTextBlock;
class UVerticalBox;
class UNF_CharacterPresetSubsystem;
class UNF_TrinketConfigDataAsset;
class UNF_TrinketDataAsset;
class UNF_TrinketLoadoutSubsystem;
class UNF_TrinketCustomizeWidget;

/** 동적으로 만든 버튼마다 어떤 항목인지 기억해 위젯에 전달한다(UButton::OnClicked는 인자가 없다). */
UCLASS()
class PROJECT_NF_API UNF_TrinketCustomizeButtonProxy : public UObject
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UNF_TrinketCustomizeWidget> Owner;
	bool bWeapon = true;
	int32 Index = INDEX_NONE;

	UFUNCTION()
	void HandleClicked();
};

/**
 * 로비의 "커스터마이징" 화면. WBP 없이 동작한다.
 *  - 처음: 왼쪽에 [캐릭터] [총기] 버튼.
 *  - 캐릭터: 화면이 어두워졌다 밝아지며 로비 캐릭터를 전신으로 비춘다.
 *            [이전 프리셋] [다음 프리셋]으로 외형을 미리 보고(끝에서 순환), [확정]하면 그 외형으로 전투에 나간다.
 *            확정하지 않고 나가면 확정해 둔 외형으로 되돌린다.
 *  - 총기: 무기 버튼 → 미리보기 무대에서 총과 악세사리를 고른다(즉시 저장). [모든 총에 적용] 가능.
 *  - "나가기": 로비 카메라로 돌아가고 매칭 시작 화면을 다시 보여 준다.
 */
UCLASS()
class PROJECT_NF_API UNF_TrinketCustomizeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 이 화면을 여는 동안 숨겨 둘 위젯(로비 시작 화면). 닫힐 때 원래 표시 상태로 되돌린다. */
	void SetReturnWidget(UUserWidget* Widget);

	void HandleWeaponClicked(int32 WeaponIndex);
	void HandleTrinketClicked(int32 TrinketIndex);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize")
	FText TitleText = NSLOCTEXT("NFTrinket", "CustomizeTitle", "커스터마이징");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize")
	FText CharacterCategoryText = NSLOCTEXT("NFTrinket", "CharacterCategory", "캐릭터");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize")
	FText WeaponCategoryText = NSLOCTEXT("NFTrinket", "WeaponCategory", "총기");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize")
	FText TrinketHeaderText = NSLOCTEXT("NFTrinket", "TrinketHeader", "악세사리");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize")
	FText NoTrinketText = NSLOCTEXT("NFTrinket", "NoTrinket", "없음");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize")
	FText ExitText = NSLOCTEXT("NFTrinket", "Exit", "나가기");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize")
	FText ApplyAllText = NSLOCTEXT("NFTrinket", "ApplyAll", "모든 총에 적용");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize")
	FText PrevPresetText = NSLOCTEXT("NFTrinket", "PrevPreset", "이전 프리셋");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize")
	FText NextPresetText = NSLOCTEXT("NFTrinket", "NextPreset", "다음 프리셋");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize")
	FText ConfirmPresetText = NSLOCTEXT("NFTrinket", "ConfirmPreset", "확정");

	/** 안내 문구를 보여 주는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize", meta = (ClampMin = "0.0"))
	float StatusDuration = 2.0f;

	/** 화면이 어두워지는 시간과 다시 밝아지는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize", meta = (ClampMin = "0.0"))
	float FadeDuration = 0.35f;

	/** 캐릭터 전신 카메라의 화각과 여유 배율(클수록 멀리서 비춘다). */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize|Character", meta = (ClampMin = "5.0", ClampMax = "170.0"))
	float CharacterCameraFieldOfView = 30.0f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Customize|Character", meta = (ClampMin = "1.0"))
	float CharacterFramingMargin = 1.7f;

private:
	enum class EMode : uint8 { Menu, Character, Weapon };

	void BuildWidgetTree();
	UButton* AddTextButton(UPanelWidget* Parent, const FText& Text, FName Name, float Width, float Height, FMargin SlotPadding);
	UTextBlock* AddLabel(UPanelWidget* Parent, const FText& Text, int32 FontSize, FMargin SlotPadding);
	static void SetButtonShown(UButton* Button, bool bShown);

	void RebuildTrinketList();
	void RefreshHighlights();
	void RefreshModeWidgets();
	void RefreshPresetLabel();

	/** 화면을 어둡게 한 뒤 OnDark를 실행하고 다시 밝힌다. */
	void FadeThrough(TFunction<void()> OnDark);

	void ShowWeaponOnStage(int32 WeaponIndex);
	void LeaveWeaponView();

	void EnterCharacterView();
	/** bRevert면 미리보기 외형을 확정해 둔 외형으로 되돌린다. */
	void LeaveCharacterView(bool bRevert);
	void ShowPreviewPreset(int32 PresetIndex);
	int32 GetBasePresetIndex() const;

	void ReturnToLobbyCamera();
	void SetDirectorSuspended(bool bSuspended);
	bool HasCameraOverride() const;
	void CloseScreen();

	UFUNCTION()
	void HandleCharacterCategoryClicked();

	UFUNCTION()
	void HandleWeaponCategoryClicked();

	UFUNCTION()
	void HandlePrevPresetClicked();

	UFUNCTION()
	void HandleNextPresetClicked();

	UFUNCTION()
	void HandleConfirmPresetClicked();

	UFUNCTION()
	void HandleExitClicked();

	/** 지금 보고 있는 총의 악세사리(없음 포함)를 커스터마이징 목록의 모든 총에 저장한다. */
	UFUNCTION()
	void HandleApplyAllClicked();

	void ShowStatus(const FText& Message);
	void ClearStatus();

	APlayerController* GetController() const;
	ANF_LobbyCameraDirector* FindDirector() const;
	AActor* FindLobbyCharacter() const;
	const UNF_TrinketDataAsset* GetSelectedTrinket() const;

	UPROPERTY(Transient)
	TObjectPtr<UNF_TrinketConfigDataAsset> Config;

	UPROPERTY(Transient)
	TObjectPtr<UNF_TrinketLoadoutSubsystem> Loadout;

	UPROPERTY(Transient)
	TObjectPtr<UNF_CharacterPresetSubsystem> Presets;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> WeaponButtons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> TrinketButtons;

	/** 악세사리 버튼 순서대로의 악세사리. 0번은 "없음"(nullptr). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UNF_TrinketDataAsset>> TrinketOptions;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNF_TrinketCustomizeButtonProxy>> Proxies;

	UPROPERTY(Transient)
	TObjectPtr<UButton> CharacterCategoryButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> WeaponCategoryButton;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> WeaponList;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> TrinketList;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> TrinketPanel;

	UPROPERTY(Transient)
	TObjectPtr<UButton> PrevPresetButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> NextPresetButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ConfirmPresetButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ExitButton;

	/** 총기 모드에서만 보이고, 총을 고르기 전에는 비활성. */
	UPROPERTY(Transient)
	TObjectPtr<UButton> ApplyAllButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PresetLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusLabel;

	FTimerHandle StatusTimer;

	TWeakObjectPtr<ANF_TrinketPreviewStage> Stage;
	TWeakObjectPtr<ACameraActor> CharacterCamera;
	TWeakObjectPtr<UUserWidget> ReturnWidget;
	ESlateVisibility ReturnWidgetVisibility = ESlateVisibility::SelfHitTestInvisible;

	FTimerHandle FadeTimer;
	EMode Mode = EMode::Menu;
	int32 SelectedWeaponIndex = INDEX_NONE;
	/** 캐릭터 모드에서 미리 보고 있는(아직 확정 전일 수 있는) 프리셋. */
	int32 PreviewPresetIndex = 0;
	bool bTransitioning = false;
	bool bClosing = false;
};
