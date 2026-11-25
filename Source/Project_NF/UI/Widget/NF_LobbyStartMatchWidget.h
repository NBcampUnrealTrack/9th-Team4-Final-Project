#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_LobbyStartMatchWidget.generated.h"

class UButton;
class UWidget;

/**
 * 로비 카메라 연출이 끝난 뒤 화면 아래에 나오는 "매칭 시작" / "커스터마이징" 버튼.
 * 매칭 시작을 누르면 매칭 UI(UNF_MatchmakingWidget)를 띄우고 자신은 닫힌다.
 * 커스터마이징을 누르면 UNF_TrinketCustomizeWidget을 띄우고, 그 화면이 닫힐 때까지 자신은 숨는다.
 */
UCLASS()
class PROJECT_NF_API UNF_LobbyStartMatchWidget : public UUserWidget
{
	GENERATED_BODY()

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

	UButton* AddRowButton(class UHorizontalBox* Row, const FText& Text, FName Name, const FLinearColor& Color, float LeftPadding);

	UPROPERTY(Transient)
	TObjectPtr<UButton> StartButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> CustomizeButton;

	/** 버튼들을 담은 줄. 나타나는 페이드를 여기에 건다. */
	UPROPERTY(Transient)
	TObjectPtr<UWidget> ButtonRow;

	float ElapsedTime = 0.0f;
	bool bClicked = false;
};
