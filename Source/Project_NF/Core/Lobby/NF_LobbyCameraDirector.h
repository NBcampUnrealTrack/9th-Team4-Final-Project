#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NF_LobbyCameraDirector.generated.h"

class APlayerController;
class UAudioComponent;
class UCameraComponent;
class UNF_MatchmakingWidget;
class USoundBase;
class UUserWidget;

/**
 * 로비 진입 연출용 카메라. L_Lobby에 배치해 쓴다.
 * 캐릭터를 멀리서 비추다가 천천히 다가가 가까이서 비춘다. 시작 시 로컬 플레이어의 뷰 타깃이 된다.
 * 연출이 끝나면 IntroFinishedWidgetClass(기본: 매칭 시작 버튼)를 띄운다.
 * 로비 배경음(Part II)을 반복 재생하고, 매칭 시작/취소에 맞춰 매칭 배경음(Part III)과 서로 바꾼다.
 * 이 액터가 있는 레벨에서는 ANF_MatchLobbyPlayerController가 매칭 UI를 바로 띄우지 않는다.
 */
UCLASS()
class PROJECT_NF_API ANF_LobbyCameraDirector : public AActor
{
	GENERATED_BODY()

public:
	ANF_LobbyCameraDirector();

	virtual void Tick(float DeltaSeconds) override;

	/** 연출을 처음부터 다시 재생한다. */
	UFUNCTION(BlueprintCallable, Category = "NF|Lobby")
	void RestartIntro();

	/** 연출을 건너뛰고 끝 자세에서 시작한다. 다음 틱에 연출 종료 화면(매칭 시작)이 뜬다. */
	UFUNCTION(BlueprintCallable, Category = "NF|Lobby")
	void SkipIntro();

	UFUNCTION(BlueprintPure, Category = "NF|Lobby")
	bool IsIntroFinished() const { return ElapsedTime >= StartDelay + Duration; }

	/**
	 * true면 매 프레임 뷰 타깃을 되찾지 않는다(커스터마이징 미리보기 카메라를 쓰는 동안).
	 * false로 되돌리면 즉시 이 카메라로 돌아온다.
	 */
	void SetCameraSuspended(bool bSuspended);

	/** 연출 카메라가 비추는 로비 캐릭터. 캐릭터 커스터마이징이 외형 미리보기에 쓴다. */
	AActor* GetFocusActor() const { return FocusActor; }

	/** 연출 카메라와 같은 정면 방향(대상 Yaw + FrontYawOffset). */
	FRotator GetFocusFrontRotation() const;

	/**
	 * 매칭 UI가 열렸을 때 호출한다. 매칭 배경음으로 바꾸고, 매칭 UI의 시작/취소 버튼에 배경음 전환을 연결한다.
	 * 매칭을 취소하면 매칭 화면을 닫고 모드 선택이 있는 시작 화면으로 돌아간다.
	 */
	void HandleMatchmakingOpened(UNF_MatchmakingWidget* MatchmakingWidget);

	/** 지금 배경음을 멈추고 MusicSwitchDelay 뒤 매칭 배경음을 반복 재생한다. 이미 매칭 배경음이면 무시한다. */
	UFUNCTION(BlueprintCallable, Category = "NF|Lobby|Music")
	void SwitchToMatchingMusic();

	/** 지금 배경음을 멈추고 MusicSwitchDelay 뒤 로비 배경음을 반복 재생한다. 이미 로비 배경음이면 무시한다. */
	UFUNCTION(BlueprintCallable, Category = "NF|Lobby|Music")
	void SwitchToLobbyMusic();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "NF|Lobby")
	TObjectPtr<UCameraComponent> Camera;

	/** 비출 대상. 비워 두면 FocusActorTag 태그가 붙은 액터를 찾는다. */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Target")
	TObjectPtr<AActor> FocusActor;

	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Target")
	FName FocusActorTag = TEXT("LobbyCharacter");

	/** 대상의 정면 방향 = 대상 Yaw + 이 값. 스켈레탈 메시는 보통 +Y가 정면이라 90도. */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Target")
	float FrontYawOffset = 90.0f;

	// ---------- 시작(먼 곳) ----------
	/** 시작 시 대상과의 수평 거리. */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Start", meta = (ClampMin = "0.0"))
	float StartDistance = 1100.0f;

	/** 시작 시 카메라 높이(대상 발 기준). */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Start")
	float StartHeight = 320.0f;

	/** 시작 시 바라보는 높이(대상 발 기준). */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Start")
	float StartLookHeight = 110.0f;

	/** 시작 시 정면에서 옆으로 돌아간 각도. 다가가면서 정면으로 돌아온다. */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Start")
	float StartOrbitDegrees = 25.0f;

	// ---------- 끝(가까운 곳) ----------
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|End", meta = (ClampMin = "0.0"))
	float EndDistance = 260.0f;

	/** 기본값은 선 자세(M_Neutral_Stand_Idle_Loop, 키 약 175) 기준이다. */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|End")
	float EndHeight = 160.0f;

	UPROPERTY(EditAnywhere, Category = "NF|Lobby|End")
	float EndLookHeight = 140.0f;

	UPROPERTY(EditAnywhere, Category = "NF|Lobby|End")
	float EndOrbitDegrees = 0.0f;

	// ---------- 시간 ----------
	/** 레벨 시작 후 카메라가 움직이기 시작할 때까지의 대기 시간. */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Timing", meta = (ClampMin = "0.0"))
	float StartDelay = 0.5f;

	/** 먼 곳에서 가까운 곳까지 다가가는 시간. */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Timing", meta = (ClampMin = "0.1"))
	float Duration = 7.0f;

	/** 가감속 세기. 클수록 처음과 끝이 더 부드럽다. */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Timing", meta = (ClampMin = "1.0"))
	float EaseExponent = 2.5f;

	/** 경기를 마치고 돌아왔을 때 인트로 대신 끝 자세에서 화면을 밝히는 시간. 0이면 바로 보여 준다. */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Timing", meta = (ClampMin = "0.0"))
	float ReturnFadeInDuration = 0.6f;

	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Camera", meta = (ClampMin = "5.0", ClampMax = "170.0"))
	float FieldOfView = 45.0f;

	/** 연출이 끝나면 띄울 화면. 비우면 아무것도 띄우지 않는다. */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|UI")
	TSubclassOf<UUserWidget> IntroFinishedWidgetClass;

	/** 로비에 들어오면 반복 재생할 배경음. 비워 두면 Dream_Raid_Part_II를 쓴다. */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Music")
	TSoftObjectPtr<USoundBase> LobbyMusic;

	/** 매칭을 시작하면 반복 재생할 배경음. 비워 두면 Dream_Raid_Part_III를 쓴다. */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Music")
	TSoftObjectPtr<USoundBase> MatchingMusic;

	/** 배경음을 멈춘 뒤 다음 배경음을 틀기까지의 시간. */
	UPROPERTY(EditAnywhere, Category = "NF|Lobby|Music", meta = (ClampMin = "0.0"))
	float MusicSwitchDelay = 0.5f;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class EMusicTrack : uint8 { None, Lobby, Matching };

	void SwitchMusic(EMusicTrack Track);
	void PlayPendingMusic();
	void StopMusic();

	UFUNCTION()
	void HandleMusicFinished();

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicComponent;

	FTimerHandle MusicSwitchTimer;
	EMusicTrack CurrentTrack = EMusicTrack::None;

	/** 다음에 틀 배경음. 전환 대기 중에도 마지막 요청을 따른다. */
	EMusicTrack PendingTrack = EMusicTrack::None;

	TWeakObjectPtr<UNF_MatchmakingWidget> BoundMatchmakingWidget;

	void ResolveFocusActor();
	void ApplyConfirmedCharacterPreset();
	APlayerController* GetLocalController() const;
	void TakeViewTarget(bool bApplyInputMode);
	void ApplyCameraTransform(float Alpha);
	void HandleIntroFinished();
	/** IntroFinishedWidgetClass(매칭 시작·모드 선택 화면)를 띄운다. */
	void ShowIntroFinishedScreen();

	/** 매칭 취소: 로비 배경음으로 바꾸고, 다음 틱에 매칭 화면을 닫아 모드 선택 화면으로 돌아간다. */
	void HandleMatchmakingCanceled();
	void ReturnToLobbyStartScreen();
	FTimerHandle ReturnToStartScreenTimer;

	float ElapsedTime = 0.0f;
	bool bIntroFinishedHandled = false;
	bool bCameraSuspended = false;
};
