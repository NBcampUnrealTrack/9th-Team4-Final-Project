#include "UI/Widget/NF_MatchOutcomePopupWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

bool UNF_MatchOutcomePopupWidget::CanPresent(const FNF_MatchResult& Result, int32 LocalTeamId)
{
	return Result.Outcome == ENF_MatchOutcome::Victory && Result.WinningTeamId > 0 && LocalTeamId > 0;
}

bool UNF_MatchOutcomePopupWidget::ApplyResult(const FNF_MatchResult& Result, int32 LocalTeamId)
{
	if (!CanPresent(Result, LocalTeamId)) return false;

	const bool bVictory = Result.WinningTeamId == LocalTeamId;

	if (IsValid(IMG_Banner))
	{
		UTexture2D* Banner = bVictory ? VictoryBanner.Get() : DefeatBanner.Get();
		if (IsValid(Banner))
		{
			IMG_Banner->SetBrushFromTexture(Banner, false);
		}
	}

	if (IsValid(IMG_Divider))
	{
		const bool bShowDivider = !bVictory && IsValid(DefeatDivider);
		if (bShowDivider)
		{
			IMG_Divider->SetBrushFromTexture(DefeatDivider.Get(), false);
		}
		IMG_Divider->SetVisibility(bShowDivider ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (IsValid(TXT_Title))
	{
		TXT_Title->SetText(bVictory ? VictoryTitle : DefeatTitle);
		TXT_Title->SetColorAndOpacity(FSlateColor(bVictory ? VictoryTitleColor : DefeatTitleColor));
	}

	if (IsValid(TXT_Subtitle))
	{
		TXT_Subtitle->SetText(bVictory ? VictorySubtitle : DefeatSubtitle);
	}

	return true;
}

void UNF_MatchOutcomePopupWidget::SetDisplayDuration(float InDuration)
{
	DisplayDuration = FMath::Max(0.0f, InDuration);
	ElapsedTime = 0.0f;
}

void UNF_MatchOutcomePopupWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ElapsedTime = 0.0f;
	SetRenderOpacity(FadeInTime > 0.0f ? 0.0f : 1.0f);
}

void UNF_MatchOutcomePopupWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	ElapsedTime += InDeltaTime;

	float Opacity = 1.0f;
	if (FadeInTime > 0.0f)
	{
		Opacity = FMath::Min(Opacity, ElapsedTime / FadeInTime);
	}
	if (DisplayDuration > 0.0f && FadeOutTime > 0.0f)
	{
		Opacity = FMath::Min(Opacity, (DisplayDuration - ElapsedTime) / FadeOutTime);
	}
	SetRenderOpacity(FMath::Clamp(Opacity, 0.0f, 1.0f));
}
