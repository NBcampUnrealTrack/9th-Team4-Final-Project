#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_LobbyStartMatchWidget.generated.h"

class UButton;

/**
 * 로비 카메라 연출이 끝난 뒤 화면 아래에 나오는 "매칭 시작" 버튼.
 * 누르면 매칭 UI(UNF_MatchmakingWidget)를 띄우고 자신은 닫힌다.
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

	/** 버튼이 나타나는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Lobby", meta = (ClampMin = "0.0"))
	float FadeInDuration = 0.6f;

private:
	void BuildWidgetTree();

	UFUNCTION()
	void HandleStartClicked();

	UPROPERTY(Transient)
	TObjectPtr<UButton> StartButton;

	float ElapsedTime = 0.0f;
	bool bClicked = false;
};
