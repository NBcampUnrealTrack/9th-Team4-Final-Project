#include "UI/Widget/NF_MatchOutcomePopupWidget.h"

#include "Components/Image.h"
#include "Data/DataAsset/NF_MatchOutcomeTextDataAsset.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

bool UNF_MatchOutcomePopupWidget::CanPresent(const FNF_MatchResult& Result, int32 LocalTeamId)
{
	// 비정상 종료는 팀 정보와 무관하게 표시한다.
	if (Result.Outcome == ENF_MatchOutcome::Aborted) return true;

	return Result.Outcome == ENF_MatchOutcome::Victory && Result.WinningTeamId > 0 && LocalTeamId > 0;
}

bool UNF_MatchOutcomePopupWidget::ApplyResult(const FNF_MatchResult& Result, int32 LocalTeamId)
{
	if (!CanPresent(Result, LocalTeamId)) return false;

	if (Result.Outcome == ENF_MatchOutcome::Aborted)
	{
		ApplyAborted(Result.EndReason);
		return true;
	}

	const bool bVictory = Result.WinningTeamId == LocalTeamId;

	if (IsValid(IMG_Banner))
	{
		UTexture2D* Banner = bVictory ? VictoryBanner.Get() : DefeatBanner.Get();
		if (IsValid(Banner))
		{
			IMG_Banner->SetBrushFromTexture(Banner, false);
		}
		IMG_Banner->SetColorAndOpacity(FLinearColor::White);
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

	const UNF_MatchOutcomeTextDataAsset* TextData = GetOutcomeTextData();

	if (IsValid(TXT_Title))
	{
		TXT_Title->SetText(bVictory ? TextData->VictoryTitle : TextData->DefeatTitle);
		TXT_Title->SetColorAndOpacity(FSlateColor(bVictory ? VictoryTitleColor : DefeatTitleColor));
	}

	if (IsValid(TXT_Subtitle))
	{
		TXT_Subtitle->SetText(bVictory ? TextData->VictorySubtitle : TextData->DefeatSubtitle);
	}

	return true;
}

void UNF_MatchOutcomePopupWidget::ApplyAborted(const ENF_MatchEndReason EndReason)
{
	if (IsValid(IMG_Banner))
	{
		UTexture2D* Banner = AbortedBanner.Get();
		FLinearColor BannerTint = FLinearColor::White;
		if (!IsValid(Banner))
		{
			Banner = DefeatBanner.Get();
			BannerTint = AbortedBannerTint;
		}
		if (IsValid(Banner))
		{
			IMG_Banner->SetBrushFromTexture(Banner, false);
		}
		IMG_Banner->SetColorAndOpacity(BannerTint);
	}

	if (IsValid(IMG_Divider))
	{
		IMG_Divider->SetVisibility(ESlateVisibility::Collapsed);
	}

	const UNF_MatchOutcomeTextDataAsset* TextData = GetOutcomeTextData();

	if (IsValid(TXT_Title))
	{
		TXT_Title->SetText(TextData->AbortedTitle);
		TXT_Title->SetColorAndOpacity(FSlateColor(AbortedTitleColor));
	}

	if (IsValid(TXT_Subtitle))
	{
		TXT_Subtitle->SetText(TextData->GetAbortedSubtitle(EndReason));
	}
}

const UNF_MatchOutcomeTextDataAsset* UNF_MatchOutcomePopupWidget::GetOutcomeTextData() const
{
	if (IsValid(OutcomeTextData))
	{
		return OutcomeTextData.Get();
	}

	UE_LOG(LogTemp, Warning, TEXT("[NF OutcomePopup] %s에 OutcomeTextData가 없어 기본 문구를 사용합니다."), *GetName());
	return GetDefault<UNF_MatchOutcomeTextDataAsset>();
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
