#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateTypes.h"
#include "NF_LobbyStartMatchWidget.generated.h"

class UButton;
class UTextBlock;
class UWidget;

/**
 * 로비 카메라 연출이 끝난 뒤 화면 아래에 나오는 "매칭 시작" / "커스터마이징" 버튼.
 * 매칭 시작을 누르면 매칭 UI(UNF_MatchmakingWidget)를 띄우고 자신은 닫힌다.
 * 커스터마이징을 누르면 UNF_TrinketCustomizeWidget을 띄우고, 그 화면이 닫힐 때까지 자신은 숨는다.
 * WBP_LobbyStartMatch(이 클래스를 부모로 한 WBP)가 있으면 그 디자인을 쓰고, 없으면 BuildWidgetTree()로 코드에서 만든다.
 */
UCLASS()
class PROJECT_NF_API UNF_LobbyStartMatchWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Project Settings > Game > NF Match의 LobbyStartWidgetClass. 비어 있거나 못 찾으면 이 C++ 클래스. */
	static TSubclassOf<UNF_LobbyStartMatchWidget> ResolveWidgetClass();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Lobby")
	FText ButtonText = NSLOCTEXT("NFLobby", "StartMatch", "매칭 시작");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Lobby")
	FText CustomizeButtonText = NSLOCTEXT("NFLobby", "Customize", "커스터마이징");

	/** 모드 버튼 글자 색. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Lobby")
	FLinearColor ModeSelectedTextColor = FLinearColor(0.90f, 0.93f, 0.97f, 1.0f);

	UPROPERTY(EditDefaultsOnly, Category = "NF|Lobby")
	FLinearColor ModeUnselectedTextColor = FLinearColor(0.62f, 0.68f, 0.76f, 1.0f);

	/** 버튼이 나타나는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Lobby", meta = (ClampMin = "0.0"))
	float FadeInDuration = 0.6f;

private:
	void BuildWidgetTree();

	UFUNCTION()
	void HandleStartClicked();

	UFUNCTION()
	void HandleCustomizeClicked();

	UFUNCTION()
	void HandleSettingsClicked();

	/** 상단 바의 "설정" 탭. 매칭 로비 컨트롤러의 옵션창을 연다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> SettingsButton;

	UButton* AddRowButton(class UHorizontalBox* Row, const FText& Text, FName Name, const FLinearColor& Color, float LeftPadding);

	/** WBP에서는 같은 이름의 위젯을 배치하면 자동으로 연결된다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> StartButton;

	/** 커스터마이징 버튼. 무기 설정이 없으면 부모(SizeBox)째로 숨기므로 SizeBox 안에 둔다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> CustomizeButton;

	/** 버튼 글자. 있으면 ButtonText / CustomizeButtonText로 채운다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StartButtonText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CustomizeButtonLabel;

	/** 매칭 모드 선택 버튼(8인 / 2v2 / 1v1). 고른 모드로 "매칭 시작"이 대기열에 들어간다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ModeStandardButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ModeDuoButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ModeDuelButton;

	/** 모드 버튼 글자. 있으면 모드 이름으로 채우고 선택 여부에 따라 색을 바꾼다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ModeStandardText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ModeDuoText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ModeDuelText;

	/** 모드 버튼 아래 강조선. 고른 모드의 것만 보인다(상단 탭의 강조선과 같은 방식). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ModeStandardAccent;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ModeDuoAccent;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ModeDuelAccent;

	/** "선택한 모드 · 2 vs 2". */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ModeSelectedText;

	UFUNCTION()
	void HandleModeStandardClicked();

	UFUNCTION()
	void HandleModeDuoClicked();

	UFUNCTION()
	void HandleModeDuelClicked();

	void SelectQueue(FName QueueId);
	/** 현재 고른 모드의 버튼만 강조한다. */
	void RefreshModeButtons();
	class UNF_MatchmakingSubsystem* GetMatchmakingSubsystem() const;

	/** WBP에 디자인된 모드 버튼 모양(선택 안 됨). 선택된 버튼은 Normal만 StartButton 모양으로 바꾼다. */
	FButtonStyle ModeUnselectedStyle;
	FButtonStyle ModeSelectedStyle;
	bool bHasModeStyles = false;
	/** WBP 없이 BuildWidgetTree()로 만든 화면인지. */
	bool bBuiltInCode = false;

	/** 버튼들을 담은 줄. 나타나는 페이드를 여기에 건다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ButtonRow;

	float ElapsedTime = 0.0f;
	bool bClicked = false;
};
