#include "Core/Title/NF_TitlePlayerController.h"

#include "Components/AudioComponent.h"
#include "Core/Audio/NF_AudioSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Kismet/GameplayStatics.h"
#include "Project_NF.h"
#include "Sound/SoundBase.h"
#include "UI/System/NF_UIManagerSubsystem.h"
#include "UI/Widget/Title/NF_TitleWidget.h"

ANF_TitlePlayerController::ANF_TitlePlayerController()
{
	TitleWidgetClass = UNF_TitleWidget::StaticClass();
	NextLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/ProjectNF/Dev/Level/L_Lobby.L_Lobby")));
	bShowMouseCursor = true;
}

void ANF_TitlePlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalPlayerController())
	{
		return;
	}

	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UNF_UIManagerSubsystem* UIManager = IsValid(LocalPlayer)
		? LocalPlayer->GetSubsystem<UNF_UIManagerSubsystem>() : nullptr;
	if (IsValid(UIManager))
	{
		const TSubclassOf<UUserWidget> WidgetClass = TitleWidgetClass
			? TSubclassOf<UUserWidget>(TitleWidgetClass)
			: TSubclassOf<UUserWidget>(UNF_TitleWidget::StaticClass());
		TitleWidget = Cast<UNF_TitleWidget>(UIManager->PushScreen(WidgetClass, ENF_ScreenInputMode::UIOnly, false));
	}

	if (IsValid(TitleWidget))
	{
		TitleWidget->OnTitleConfirmed.AddDynamic(this, &ThisClass::HandleTitleConfirmed);
		TitleWidget->OnTitleTransitionFinished.AddDynamic(this, &ThisClass::HandleTitleTransitionFinished);
	}
	else
	{
		UE_LOG(LogProject_NF, Error, TEXT("Title widget could not be created."));
	}

	if (IsValid(TitleMusic))
	{
		// BGM·마스터 볼륨이 적용되도록 오디오 서브시스템으로 재생한다.
		UNF_AudioSubsystem* Audio = UNF_AudioSubsystem::Get(this);
		MusicComponent = Audio ? Audio->PlayMusic(TitleMusic, 1.0f, true) : nullptr;
	}
}

void ANF_TitlePlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(MusicComponent))
	{
		MusicComponent->Stop();
		MusicComponent = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void ANF_TitlePlayerController::HandleTitleConfirmed()
{
	if (IsValid(ConfirmSound))
	{
		UGameplayStatics::PlaySound2D(this, ConfirmSound);
	}
	if (IsValid(MusicComponent))
	{
		MusicComponent->FadeOut(MusicFadeOutDuration, 0.0f);
	}
}

void ANF_TitlePlayerController::HandleTitleTransitionFinished()
{
	if (NextLevel.IsNull())
	{
		UE_LOG(LogProject_NF, Warning, TEXT("Title NextLevel is not set."));
		return;
	}
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, NextLevel);
}
