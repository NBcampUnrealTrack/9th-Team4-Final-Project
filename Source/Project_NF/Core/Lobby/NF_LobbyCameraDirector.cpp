#include "Core/Lobby/NF_LobbyCameraDirector.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/Settings/Customization/NF_CharacterPresetSubsystem.h"
#include "Core/Match/NF_MatchmakingSubsystem.h"
#include "Engine/GameInstance.h"
#include "Core/Lobby/NF_LobbyCharacterPreview.h"
#include "Components/AudioComponent.h"
#include "Core/Audio/NF_AudioSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UI/System/NF_UIManagerSubsystem.h"
#include "UI/Widget/Lobby/NF_LobbyStartMatchWidget.h"
#include "UI/Widget/Lobby/NF_MatchmakingWidget.h"

ANF_LobbyCameraDirector::ANF_LobbyCameraDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	RootComponent = Camera;

	IntroFinishedWidgetClass = UNF_LobbyStartMatchWidget::StaticClass();
}

void ANF_LobbyCameraDirector::BeginPlay()
{
	Super::BeginPlay();
	Camera->SetFieldOfView(FieldOfView);
	ResolveFocusActor();
	ApplyConfirmedCharacterPreset();

	// 경기를 마치고 돌아왔으면 진입 인트로를 다시 보여 주지 않고 바로 매칭 시작 화면으로 간다.
	UGameInstance* GameInstance = GetGameInstance();
	UNF_MatchmakingSubsystem* Matchmaking = GameInstance ? GameInstance->GetSubsystem<UNF_MatchmakingSubsystem>() : nullptr;
	if (Matchmaking && Matchmaking->ConsumeReturnedFromMatch())
	{
		SkipIntro();
	}
	else
	{
		RestartIntro();
	}

	if (LobbyMusic.IsNull())
	{
		LobbyMusic = TSoftObjectPtr<USoundBase>(FSoftObjectPath(
			TEXT("/Game/ProjectNF/Dev/Resource/Sound/UI/Dream_Raid_Part_II.Dream_Raid_Part_II")));
	}
	if (MatchingMusic.IsNull())
	{
		MatchingMusic = TSoftObjectPtr<USoundBase>(FSoftObjectPath(
			TEXT("/Game/ProjectNF/Dev/Resource/Sound/UI/Dream_Raid_Part_III.Dream_Raid_Part_III")));
	}

	// 로비에 들어오면 바로 로비 배경음을 튼다.
	PendingTrack = EMusicTrack::Lobby;
	PlayPendingMusic();
}

void ANF_LobbyCameraDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopMusic();
	if (UNF_MatchmakingWidget* Widget = BoundMatchmakingWidget.Get())
	{
		Widget->OnStartRequested.RemoveAll(this);
		Widget->OnCancelRequested.RemoveAll(this);
	}
	BoundMatchmakingWidget.Reset();
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------------
// Music

void ANF_LobbyCameraDirector::HandleMatchmakingOpened(UNF_MatchmakingWidget* MatchmakingWidget)
{
	if (IsValid(MatchmakingWidget) && BoundMatchmakingWidget.Get() != MatchmakingWidget)
	{
		if (UNF_MatchmakingWidget* Previous = BoundMatchmakingWidget.Get())
		{
			Previous->OnStartRequested.RemoveAll(this);
			Previous->OnCancelRequested.RemoveAll(this);
		}
		MatchmakingWidget->OnStartRequested.AddUObject(this, &ThisClass::SwitchToMatchingMusic);
		MatchmakingWidget->OnCancelRequested.AddUObject(this, &ThisClass::HandleMatchmakingCanceled);
		BoundMatchmakingWidget = MatchmakingWidget;
	}
	SwitchToMatchingMusic();
}

void ANF_LobbyCameraDirector::HandleMatchmakingCanceled()
{
	SwitchToLobbyMusic();
	// 취소 버튼의 클릭 처리 도중에 그 버튼이 있는 화면을 지우지 않도록 다음 틱으로 미룬다.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::ReturnToLobbyStartScreen);
	}
}

void ANF_LobbyCameraDirector::ReturnToLobbyStartScreen()
{
	// 취소가 실제로 반영됐을 때만 돌아간다(이미 팀이 확정돼 서버로 넘어가는 중이면 그대로 둔다).
	const UGameInstance* GameInstance = GetGameInstance();
	const UNF_MatchmakingSubsystem* Matchmaking = GameInstance ? GameInstance->GetSubsystem<UNF_MatchmakingSubsystem>() : nullptr;
	if (Matchmaking && Matchmaking->GetMatchState() != ENFMatchState::Canceled && Matchmaking->GetMatchState() != ENFMatchState::Ended)
	{
		return;
	}

	APlayerController* Controller = GetLocalController();
	ULocalPlayer* LocalPlayer = Controller ? Controller->GetLocalPlayer() : nullptr;
	UNF_UIManagerSubsystem* UIManager = LocalPlayer ? LocalPlayer->GetSubsystem<UNF_UIManagerSubsystem>() : nullptr;
	if (!IsValid(UIManager))
	{
		return;
	}
	if (UNF_MatchmakingWidget* Widget = BoundMatchmakingWidget.Get())
	{
		Widget->OnStartRequested.RemoveAll(this);
		Widget->OnCancelRequested.RemoveAll(this);
		UIManager->RemoveWidget(Widget);
	}
	BoundMatchmakingWidget.Reset();
	ShowIntroFinishedScreen();
}

void ANF_LobbyCameraDirector::SwitchToMatchingMusic()
{
	SwitchMusic(EMusicTrack::Matching);
}

void ANF_LobbyCameraDirector::SwitchToLobbyMusic()
{
	SwitchMusic(EMusicTrack::Lobby);
}

void ANF_LobbyCameraDirector::SwitchMusic(const EMusicTrack Track)
{
	// 같은 곡을 이미 틀고 있거나 틀 예정이면 다시 시작하지 않는다.
	if (PendingTrack == Track || (PendingTrack == EMusicTrack::None && CurrentTrack == Track))
	{
		return;
	}

	StopMusic();
	PendingTrack = Track;

	UWorld* World = GetWorld();
	if (World && MusicSwitchDelay > 0.0f)
	{
		World->GetTimerManager().SetTimer(MusicSwitchTimer, this, &ThisClass::PlayPendingMusic, MusicSwitchDelay, false);
	}
	else
	{
		PlayPendingMusic();
	}
}

void ANF_LobbyCameraDirector::PlayPendingMusic()
{
	const EMusicTrack Track = PendingTrack;
	PendingTrack = EMusicTrack::None;
	CurrentTrack = Track;

	const TSoftObjectPtr<USoundBase>& Music = Track == EMusicTrack::Matching ? MatchingMusic : LobbyMusic;
	USoundBase* Sound = Track == EMusicTrack::None ? nullptr : Music.LoadSynchronous();
	if (!IsValid(Sound))
	{
		return;
	}

	// 사운드 에셋에 루프가 꺼져 있어도 끝날 때마다 다시 재생한다. 레벨을 떠나면 EndPlay에서 정리한다.
	// 오디오 서브시스템(BGM·마스터 볼륨 적용)으로 재생하고, 컴포넌트는 이 액터가 직접 관리한다.
	UNF_AudioSubsystem* Audio = UNF_AudioSubsystem::Get(this);
	MusicComponent = Audio ? Audio->PlayMusic(Sound, 1.0f, false) : nullptr;
	if (IsValid(MusicComponent))
	{
		MusicComponent->OnAudioFinished.AddDynamic(this, &ThisClass::HandleMusicFinished);
	}
}

void ANF_LobbyCameraDirector::HandleMusicFinished()
{
	if (IsValid(MusicComponent))
	{
		MusicComponent->Play(0.0f);
	}
}

void ANF_LobbyCameraDirector::StopMusic()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(MusicSwitchTimer);
	}
	if (IsValid(MusicComponent))
	{
		MusicComponent->OnAudioFinished.RemoveAll(this);
		MusicComponent->Stop();
	}
	MusicComponent = nullptr;
	CurrentTrack = EMusicTrack::None;
	PendingTrack = EMusicTrack::None;
}

void ANF_LobbyCameraDirector::RestartIntro()
{
	ElapsedTime = 0.0f;
	bIntroFinishedHandled = false;
	ApplyCameraTransform(0.0f);
	TakeViewTarget(true);
}

void ANF_LobbyCameraDirector::SkipIntro()
{
	// 시간을 끝으로 옮기면 Tick이 끝 자세를 유지하고, 아직 처리하지 않은 종료 화면을 다음 틱에 띄운다.
	ElapsedTime = StartDelay + Duration;
	bIntroFinishedHandled = false;
	ApplyCameraTransform(1.0f);
	TakeViewTarget(true);

	const APlayerController* Controller = GetLocalController();
	if (ReturnFadeInDuration > 0.0f && Controller && Controller->PlayerCameraManager)
	{
		Controller->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, ReturnFadeInDuration, FLinearColor::Black);
	}
}

void ANF_LobbyCameraDirector::SetCameraSuspended(const bool bSuspended)
{
	bCameraSuspended = bSuspended;
	if (!bCameraSuspended)
	{
		TakeViewTarget(false);
	}
}

FRotator ANF_LobbyCameraDirector::GetFocusFrontRotation() const
{
	const float BaseYaw = IsValid(FocusActor) ? FocusActor->GetActorRotation().Yaw : 0.0f;
	return FRotator(0.0f, BaseYaw + FrontYawOffset, 0.0f);
}

void ANF_LobbyCameraDirector::ApplyConfirmedCharacterPreset()
{
	// 확정한 캐릭터 프리셋이 있으면 로비에 들어올 때부터 그 외형으로 보여 준다.
	const APlayerController* Controller = GetLocalController();
	const ULocalPlayer* LocalPlayer = Controller ? Controller->GetLocalPlayer() : nullptr;
	const UNF_CharacterPresetSubsystem* Presets = LocalPlayer ? LocalPlayer->GetSubsystem<UNF_CharacterPresetSubsystem>() : nullptr;
	if (Presets && Presets->HasConfirmed())
	{
		FNF_LobbyCharacterPreview::ApplyPreset(FocusActor, Presets->GetConfirmedIndex());
	}
}

void ANF_LobbyCameraDirector::ResolveFocusActor()
{
	if (IsValid(FocusActor) || FocusActorTag.IsNone())
	{
		return;
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(FocusActorTag))
		{
			FocusActor = *It;
			return;
		}
	}
}

APlayerController* ANF_LobbyCameraDirector::GetLocalController() const
{
	APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0);
	return IsValid(Controller) && Controller->IsLocalController() ? Controller : nullptr;
}

void ANF_LobbyCameraDirector::TakeViewTarget(const bool bApplyInputMode)
{
	APlayerController* Controller = GetLocalController();
	if (!Controller)
	{
		return;
	}
	if (Controller->GetViewTarget() != this)
	{
		Controller->SetViewTarget(this);
	}
	if (bApplyInputMode)
	{
		// 연출 중에는 커서를 숨긴다. 이후 UI 화면이 뜨면 UI 매니저가 입력 모드를 다시 잡는다.
		Controller->SetInputMode(FInputModeGameOnly());
		Controller->bShowMouseCursor = false;
	}
}

void ANF_LobbyCameraDirector::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 컨트롤러가 늦게 생기거나 빙의 등으로 뷰 타깃이 바뀌어도 연출 카메라를 유지한다.
	if (!bCameraSuspended)
	{
		TakeViewTarget(false);
	}

	ElapsedTime += DeltaSeconds;
	const float T = FMath::Clamp((ElapsedTime - StartDelay) / Duration, 0.0f, 1.0f);
	ApplyCameraTransform(FMath::InterpEaseInOut(0.0f, 1.0f, T, EaseExponent));

	if (!bIntroFinishedHandled && IsIntroFinished())
	{
		bIntroFinishedHandled = true;
		HandleIntroFinished();
	}
}

void ANF_LobbyCameraDirector::HandleIntroFinished()
{
	ShowIntroFinishedScreen();
}

void ANF_LobbyCameraDirector::ShowIntroFinishedScreen()
{
	APlayerController* Controller = GetLocalController();
	ULocalPlayer* LocalPlayer = Controller ? Controller->GetLocalPlayer() : nullptr;
	UNF_UIManagerSubsystem* UIManager = LocalPlayer ? LocalPlayer->GetSubsystem<UNF_UIManagerSubsystem>() : nullptr;
	if (IsValid(UIManager) && IntroFinishedWidgetClass)
	{
		// 기본값(C++ 로비 시작 화면)이면 설정에 지정된 WBP로 바꿔 띄운다. 레벨에서 다른 클래스를 지정했다면 그대로 쓴다.
		TSubclassOf<UUserWidget> WidgetClass = IntroFinishedWidgetClass;
		if (WidgetClass == UNF_LobbyStartMatchWidget::StaticClass())
		{
			WidgetClass = UNF_LobbyStartMatchWidget::ResolveWidgetClass();
		}
		UIManager->PushScreen(WidgetClass, ENF_ScreenInputMode::GameAndUI, false);
	}
}

void ANF_LobbyCameraDirector::ApplyCameraTransform(const float Alpha)
{
	const FVector Base = IsValid(FocusActor) ? FocusActor->GetActorLocation() : GetActorLocation();
	const float BaseYaw = (IsValid(FocusActor) ? FocusActor->GetActorRotation().Yaw : 0.0f) + FrontYawOffset;

	const float Distance = FMath::Lerp(StartDistance, EndDistance, Alpha);
	const float Height = FMath::Lerp(StartHeight, EndHeight, Alpha);
	const float LookHeight = FMath::Lerp(StartLookHeight, EndLookHeight, Alpha);
	const float Yaw = BaseYaw + FMath::Lerp(StartOrbitDegrees, EndOrbitDegrees, Alpha);

	const FVector Direction = FRotator(0.0f, Yaw, 0.0f).Vector();
	const FVector CameraLocation = Base + Direction * Distance + FVector(0.0f, 0.0f, Height);
	const FVector LookTarget = Base + FVector(0.0f, 0.0f, LookHeight);

	SetActorLocationAndRotation(CameraLocation, (LookTarget - CameraLocation).Rotation());
}
