#include "UI/Component/NF_FadeWidgetComponent.h"

#include "Blueprint/UserWidget.h"
#include "Engine/World.h"
#include "TimerManager.h"

void UNF_FadeWidgetComponent::SetComponentVisibleWithFade(UWidgetComponent* Component, const bool bNewVisible)
{
	if (!IsValid(Component)) return;

	if (UNF_FadeWidgetComponent* FadeComponent = Cast<UNF_FadeWidgetComponent>(Component))
	{
		FadeComponent->SetVisibleWithFade(bNewVisible);
		return;
	}
	Component->SetVisibility(bNewVisible);
}

void UNF_FadeWidgetComponent::SetVisibleWithFade(const bool bNewVisible)
{
	const float Duration = bNewVisible ? FadeInDuration : FadeOutDuration;
	if (Duration <= KINDA_SMALL_NUMBER || !IsValid(GetWorld()))
	{
		SetVisibleImmediate(bNewVisible);
		return;
	}

	if (bNewVisible)
	{
		if (!IsVisible())
		{
			CurrentOpacity = 0.0f;
			ApplyOpacity(0.0f);
			SetVisibility(true);
		}
		TargetOpacity = 1.0f;
	}
	else
	{
		// 이미 숨겨진 상태면 할 일이 없다.
		if (!IsVisible())
		{
			StopFadeTimer();
			TargetOpacity = 0.0f;
			return;
		}
		TargetOpacity = 0.0f;
	}

	if (FMath::IsNearlyEqual(CurrentOpacity, TargetOpacity))
	{
		StopFadeTimer();
		return;
	}
	StartFadeTimer();
}

void UNF_FadeWidgetComponent::SetVisibleImmediate(const bool bNewVisible)
{
	StopFadeTimer();
	const bool bWasVisible = IsVisible();

	TargetOpacity = bNewVisible ? 1.0f : 0.0f;
	CurrentOpacity = 1.0f;
	ApplyOpacity(1.0f);
	SetVisibility(bNewVisible);

	if (!bNewVisible && bWasVisible)
	{
		OnFadeOutFinished();
	}
}

void UNF_FadeWidgetComponent::StartFadeTimer()
{
	UWorld* World = GetWorld();
	if (!IsValid(World)) return;

	FTimerManager& TimerManager = World->GetTimerManager();
	if (TimerManager.IsTimerActive(FadeTimer)) return;

	LastFadeTime = World->GetRealTimeSeconds();
	TimerManager.SetTimer(FadeTimer, this, &ThisClass::TickFade, 1.0f / 60.0f, true);
}

void UNF_FadeWidgetComponent::StopFadeTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FadeTimer);
	}
	FadeTimer.Invalidate();
}

void UNF_FadeWidgetComponent::TickFade()
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		StopFadeTimer();
		return;
	}

	const double Now = World->GetRealTimeSeconds();
	const float DeltaTime = static_cast<float>(Now - LastFadeTime);
	LastFadeTime = Now;

	const bool bFadingIn = TargetOpacity > CurrentOpacity;
	const float Duration = FMath::Max(bFadingIn ? FadeInDuration : FadeOutDuration, KINDA_SMALL_NUMBER);
	CurrentOpacity = FMath::FInterpConstantTo(CurrentOpacity, TargetOpacity, DeltaTime, 1.0f / Duration);
	ApplyOpacity(CurrentOpacity);

	if (!FMath::IsNearlyEqual(CurrentOpacity, TargetOpacity)) return;

	CurrentOpacity = TargetOpacity;
	StopFadeTimer();
	if (TargetOpacity <= 0.0f)
	{
		FinishHide();
	}
}

void UNF_FadeWidgetComponent::FinishHide()
{
	SetVisibility(false);
	// 다음 표시는 보이기 시점에 다시 0에서 시작한다.
	CurrentOpacity = 1.0f;
	ApplyOpacity(1.0f);
	OnFadeOutFinished();
}

void UNF_FadeWidgetComponent::ApplyOpacity(const float Opacity) const
{
	if (UUserWidget* NFWidget = GetUserWidgetObject())
	{
		NFWidget->SetRenderOpacity(Opacity);
	}
}

void UNF_FadeWidgetComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopFadeTimer();
	Super::EndPlay(EndPlayReason);
}
