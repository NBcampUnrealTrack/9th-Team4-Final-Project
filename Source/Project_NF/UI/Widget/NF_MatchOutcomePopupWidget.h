#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Data/Struct/NF_MatchResult.h"
#include "NF_MatchOutcomePopupWidget.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;

// 매치 종료 직후 결과 화면 전에 잠깐 표시되는 승리/패배 배너.
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_MatchOutcomePopupWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// 로컬 팀 기준으로 승리/패배 표시를 결정한다. 표시할 수 없는 결과면 false.
	bool ApplyResult(const FNF_MatchResult& Result, int32 LocalTeamId);

	// 페이드 아웃 시점을 계산하기 위한 전체 표시 시간.
	void SetDisplayDuration(float InDuration);

	static bool CanPresent(const FNF_MatchResult& Result, int32 LocalTeamId);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> IMG_Banner;

	// 패배 배너에만 쓰는 별도 구분선. 승리 배너는 구분선이 포함되어 있다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> IMG_Divider;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TXT_Title;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TXT_Subtitle;

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Victory")
	TObjectPtr<UTexture2D> VictoryBanner;

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Victory")
	FText VictoryTitle = NSLOCTEXT("NFOutcomePopup", "VictoryTitle", "승리");

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Victory")
	FText VictorySubtitle = NSLOCTEXT("NFOutcomePopup", "VictorySubtitle", "탈출에 성공했습니다.");

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Victory")
	FLinearColor VictoryTitleColor = FLinearColor(1.0f, 0.78f, 0.28f, 1.0f);

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Defeat")
	TObjectPtr<UTexture2D> DefeatBanner;

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Defeat")
	TObjectPtr<UTexture2D> DefeatDivider;

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Defeat")
	FText DefeatTitle = NSLOCTEXT("NFOutcomePopup", "DefeatTitle", "패배");

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Defeat")
	FText DefeatSubtitle = NSLOCTEXT("NFOutcomePopup", "DefeatSubtitle", "다른 팀이 먼저 탈출했습니다.");

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Defeat")
	FLinearColor DefeatTitleColor = FLinearColor(1.0f, 0.36f, 0.38f, 1.0f);

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Fade", meta = (ClampMin = "0.0", Units = "s"))
	float FadeInTime = 0.25f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Fade", meta = (ClampMin = "0.0", Units = "s"))
	float FadeOutTime = 0.4f;

private:
	float DisplayDuration = 0.0f;
	float ElapsedTime = 0.0f;
};
