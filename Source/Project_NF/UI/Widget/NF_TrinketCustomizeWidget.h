#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_TrinketCustomizeWidget.generated.h"

class APlayerController;
class ANF_LobbyCameraDirector;
class ANF_TrinketPreviewStage;
class UButton;
class UPanelWidget;
class UTextBlock;
class UVerticalBox;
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
 *  - 왼쪽: Config의 PreviewWeapons 순서대로 무기 버튼.
 *  - 무기를 누르면 화면이 어두워졌다 밝아지며 미리보기 무대(ANF_TrinketPreviewStage)에 그 총이 보인다.
 *  - 오른쪽: 그 총에 장착할 수 있는 악세사리 버튼("없음" 포함). 누르면 바로 장착되고 저장된다.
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

	UPROPERTY(EditDefaultsOnly, Category = "NF|Trinket")
	FText TitleText = NSLOCTEXT("NFTrinket", "CustomizeTitle", "커스터마이징");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Trinket")
	FText TrinketHeaderText = NSLOCTEXT("NFTrinket", "TrinketHeader", "악세사리");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Trinket")
	FText NoTrinketText = NSLOCTEXT("NFTrinket", "NoTrinket", "없음");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Trinket")
	FText ExitText = NSLOCTEXT("NFTrinket", "Exit", "나가기");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Trinket")
	FText ApplyAllText = NSLOCTEXT("NFTrinket", "ApplyAll", "모든 총에 적용");

	/** "모든 총에 적용" 후 안내 문구를 보여 주는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Trinket", meta = (ClampMin = "0.0"))
	float StatusDuration = 2.0f;

	/** 화면이 어두워지는 시간과 다시 밝아지는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Trinket", meta = (ClampMin = "0.0"))
	float FadeDuration = 0.35f;

private:
	void BuildWidgetTree();
	UButton* AddTextButton(UPanelWidget* Parent, const FText& Text, FName Name, float Width, float Height, FMargin SlotPadding);
	UTextBlock* AddLabel(UPanelWidget* Parent, const FText& Text, int32 FontSize, FMargin SlotPadding);

	void RebuildTrinketList();
	void RefreshHighlights();

	/** 화면을 어둡게 한 뒤 OnDark를 실행하고 다시 밝힌다. */
	void FadeThrough(TFunction<void()> OnDark);
	void ShowWeaponOnStage(int32 WeaponIndex);
	void ReturnToLobbyCamera();
	void CloseScreen();

	UFUNCTION()
	void HandleExitClicked();

	/** 지금 보고 있는 총의 악세사리(없음 포함)를 커스터마이징 목록의 모든 총에 저장한다. */
	UFUNCTION()
	void HandleApplyAllClicked();

	void ShowStatus(const FText& Message);
	void ClearStatus();

	APlayerController* GetController() const;
	ANF_LobbyCameraDirector* FindDirector() const;
	const UNF_TrinketDataAsset* GetSelectedTrinket() const;

	UPROPERTY(Transient)
	TObjectPtr<UNF_TrinketConfigDataAsset> Config;

	UPROPERTY(Transient)
	TObjectPtr<UNF_TrinketLoadoutSubsystem> Loadout;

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
	TObjectPtr<UVerticalBox> WeaponList;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> TrinketList;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> TrinketPanel;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ExitButton;

	/** 총을 고르기 전에는 비활성. */
	UPROPERTY(Transient)
	TObjectPtr<UButton> ApplyAllButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusLabel;

	FTimerHandle StatusTimer;

	TWeakObjectPtr<ANF_TrinketPreviewStage> Stage;
	TWeakObjectPtr<UUserWidget> ReturnWidget;
	ESlateVisibility ReturnWidgetVisibility = ESlateVisibility::SelfHitTestInvisible;

	FTimerHandle FadeTimer;
	int32 SelectedWeaponIndex = INDEX_NONE;
	bool bTransitioning = false;
	bool bClosing = false;
};
