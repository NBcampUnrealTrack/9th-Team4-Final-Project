#include "Core/Title/NF_TitlePlayerController.h"

#include "Components/AudioComponent.h"
#include "Core/Audio/NF_AudioSubsystem.h"
#include "Core/Match/NF_MatchmakingSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/MessageDialog.h"
#include "Misc/NetworkVersion.h"
#include "OnlineSubsystem.h"
#include "Project_NF.h"
#include "steam/steam_api.h"
#include "Sound/SoundBase.h"
#include "UI/System/NF_UIManagerSubsystem.h"
#include "UI/Widget/Title/NF_TitleWidget.h"
#include "UI/Widget/Title/NF_SteamRequiredWidget.h"

ANF_TitlePlayerController::ANF_TitlePlayerController()
{
	TitleWidgetClass = UNF_TitleWidget::StaticClass();
	NextLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/ProjectNF/Dev/Level/L_Lobby.L_Lobby")));
	SteamRequiredWidgetClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(TEXT("/Game/ProjectNF/Dev/UI/BluePrint/Title/WBP_SteamRequired.WBP_SteamRequired_C")));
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

	// 서버가 다른 버전이라며 접속을 거절하면 엔진이 이 타이틀 맵으로 돌려보낸다. 안내 창을 띄우고 종료한다.
	const UGameInstance* GameInstance = GetGameInstance();
	const UNF_MatchmakingSubsystem* Matchmaking = GameInstance ? GameInstance->GetSubsystem<UNF_MatchmakingSubsystem>() : nullptr;
	if (Matchmaking && Matchmaking->HasVersionMismatch())
	{
		UE_LOG(LogProject_NF, Error, TEXT("Returned to title after a game version mismatch. Showing the version notice; the game quits from there."));
		ShowVersionMismatchNotice();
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

void ANF_TitlePlayerController::ShowSteamRequiredNotice()
{
	// Steam 안내는 WBP에 적힌 문구를 그대로 쓴다.
	ShowQuitNotice(FText::GetEmpty(),
		FText::FromString(TEXT("Steam과 연동되어 있지 않습니다.\n\nSteam을 실행해 로그인한 뒤 게임을 다시 시작해 주세요.\n(게임이 켜진 뒤에 Steam을 켜면 연동되지 않습니다.)")),
		FText::FromString(TEXT("Steam 연동 필요")));
}

void ANF_TitlePlayerController::ShowVersionMismatchNotice()
{
	bQuitNoticeShown = true;
	const FText Message = FText::Format(FText::FromString(
		TEXT("서버와 게임 버전이 다릅니다. (현재 버전: {0})\n\n최신 버전으로 업데이트한 뒤 다시 실행해 주세요.")),
		FText::FromString(FNetworkVersion::GetProjectVersion()));
	ShowQuitNotice(Message, Message, FText::FromString(TEXT("게임 버전 불일치")));
}

void ANF_TitlePlayerController::ShowQuitNotice(const FText& Message, const FText& FallbackMessage, const FText& FallbackTitle)
{
	// 게임 안 안내 창(WBP)을 띄운다. 창의 버튼이나 Enter/Esc로 종료한다.
	const TSubclassOf<UUserWidget> NoticeClass = SteamRequiredWidgetClass.LoadSynchronous();
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UNF_UIManagerSubsystem* UIManager = IsValid(LocalPlayer) ? LocalPlayer->GetSubsystem<UNF_UIManagerSubsystem>() : nullptr;
	if (UUserWidget* Notice = NoticeClass && IsValid(UIManager)
		? UIManager->PushScreen(NoticeClass, ENF_ScreenInputMode::UIOnly, false) : nullptr)
	{
		if (UNF_SteamRequiredWidget* QuitNotice = Cast<UNF_SteamRequiredWidget>(Notice))
		{
			QuitNotice->SetMessage(Message);
		}
		return;
	}

	// WBP를 못 띄우면 Windows 안내 창으로 대신 알리고 종료한다.
	UE_LOG(LogProject_NF, Warning, TEXT("Quit notice widget could not be shown; using a system message box."));
	FMessageDialog::Open(EAppMsgType::Ok, FallbackMessage, FallbackTitle);
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

bool ANF_TitlePlayerController::IsSteamReadyForLobby(FString& OutReason)
{
	// 게임 시작 때 Steam이 꺼져 있으면 기본 온라인 기능이 NULL로 정해지고, 나중에 Steam을 켜도 바뀌지 않는다.
	// 그 상태로 로비에 들어가면 매칭이 Steam이 아니라 오프라인 기능으로 돌아 아무와도 매칭되지 않는다.
	const IOnlineSubsystem* DefaultSubsystem = IOnlineSubsystem::Get();
	const FName DefaultName = DefaultSubsystem ? DefaultSubsystem->GetSubsystemName() : NAME_None;
	if (DefaultName != STEAM_SUBSYSTEM)
	{
		OutReason = FString::Printf(TEXT("default online subsystem is %s"), *DefaultName.ToString());
		return false;
	}
	if (SteamAPI_GetHSteamUser() == 0 || !SteamUser())
	{
		OutReason = TEXT("Steam API is not initialized");
		return false;
	}
	if (!SteamUser()->BLoggedOn())
	{
		OutReason = TEXT("Steam user is not logged on");
		return false;
	}
	return true;
}

void ANF_TitlePlayerController::HandleTitleTransitionFinished()
{
	// 버전 불일치 안내 중에는 로비로 넘어가지 않는다(안내 창에서 종료만 할 수 있다).
	if (bQuitNoticeShown) return;

	// 에디터(PIE)와 -NFAllowNoSteam 실행은 Steam 없이 테스트할 수 있게 확인하지 않는다.
	if (!GIsEditor && !FParse::Param(FCommandLine::Get(), TEXT("NFAllowNoSteam")))
	{
		FString Reason;
		if (!IsSteamReadyForLobby(Reason))
		{
			UE_LOG(LogProject_NF, Error, TEXT("Steam is not ready (%s). Showing the Steam notice; the game quits from there."), *Reason);
			ShowSteamRequiredNotice();
			return;
		}
	}

	if (NextLevel.IsNull())
	{
		UE_LOG(LogProject_NF, Warning, TEXT("Title NextLevel is not set."));
		return;
	}
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, NextLevel);
}
