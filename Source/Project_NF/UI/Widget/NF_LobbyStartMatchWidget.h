#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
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

	/** 버튼들을 담은 줄. 나타나는 페이드를 여기에 건다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ButtonRow;

	float ElapsedTime = 0.0f;
	bool bClicked = false;
};
