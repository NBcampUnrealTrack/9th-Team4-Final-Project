#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Common/Data/Struct/NF_MatchResult.h"
#include "Common/Data/Interface/NF_UIFadeInterface.h"
#include "NF_MatchOutcomePopupWidget.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;
class UNF_MatchOutcomeTextDataAsset;

// 매치 종료 직후 결과 화면 전에 잠깐 표시되는 승리/패배/매치 종료(비정상 종료) 배너.
// 페이드는 UIManager가 처리하고, 이 위젯은 시간만 제공한다.
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_MatchOutcomePopupWidget : public UUserWidget, public INF_UIFadeInterface
{
	GENERATED_BODY()

public:
	// 로컬 팀 기준으로 승리/패배 표시를 결정한다. 비정상 종료는 팀과 무관하게 매치 종료로 표시한다. 표시할 수 없는 결과면 false.
	bool ApplyResult(const FNF_MatchResult& Result, int32 LocalTeamId);

	static bool CanPresent(const FNF_MatchResult& Result, int32 LocalTeamId);

	virtual float GetUIFadeInDuration_Implementation() const override { return FadeInTime; }
	virtual float GetUIFadeOutDuration_Implementation() const override { return FadeOutTime; }

protected:

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> IMG_Banner;

	// 패배 배너에만 쓰는 별도 구분선. 승리 배너는 구분선이 포함되어 있다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> IMG_Divider;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TXT_Title;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TXT_Subtitle;

	// 승리/패배/매치 종료 문구. 비어 있으면 C++ 기본 문구를 쓴다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Text")
	TObjectPtr<UNF_MatchOutcomeTextDataAsset> OutcomeTextData;

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Victory")
	TObjectPtr<UTexture2D> VictoryBanner;

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Victory")
	FLinearColor VictoryTitleColor = FLinearColor(1.0f, 0.78f, 0.28f, 1.0f);

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Defeat")
	TObjectPtr<UTexture2D> DefeatBanner;

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Defeat")
	TObjectPtr<UTexture2D> DefeatDivider;

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Defeat")
	FLinearColor DefeatTitleColor = FLinearColor(1.0f, 0.36f, 0.38f, 1.0f);

	// 비우면 DefeatBanner에 AbortedBannerTint를 입혀 사용한다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Aborted")
	TObjectPtr<UTexture2D> AbortedBanner;

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Aborted")
	FLinearColor AbortedBannerTint = FLinearColor(0.35f, 0.35f, 0.35f, 1.0f);

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Aborted")
	FLinearColor AbortedTitleColor = FLinearColor(0.6f, 0.6f, 0.6f, 1.0f);

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Fade", meta = (ClampMin = "0.0", Units = "s"))
	float FadeInTime = 0.25f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|OutcomePopup|Fade", meta = (ClampMin = "0.0", Units = "s"))
	float FadeOutTime = 0.4f;

private:
	void ApplyAborted(ENF_MatchEndReason EndReason);
	const UNF_MatchOutcomeTextDataAsset* GetOutcomeTextData() const;
};
