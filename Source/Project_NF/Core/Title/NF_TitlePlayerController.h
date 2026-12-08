#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "NF_TitlePlayerController.generated.h"

class UAudioComponent;
class USoundBase;
class UNF_TitleWidget;

/**
 * 타이틀 화면을 띄우고, "아무 키나 누르기"가 확정되면 다음 레벨로 이동한다.
 * 패키지 게임은 Steam이 켜져 있고 로그인된 경우에만 이동하고, 아니면 게임 안 안내 창(WBP_SteamRequired)을 띄운 뒤 종료한다
 * (에디터와 -NFAllowNoSteam 실행은 확인하지 않는다).
 * Blueprint 자식(BP_NF_TitlePlayerController)에서 위젯/사운드/다음 레벨을 지정한다.
 */
UCLASS()
class PROJECT_NF_API ANF_TitlePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ANF_TitlePlayerController();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** 비워 두면 C++ 기본 타이틀(UNF_TitleWidget)이 표시된다. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title")
	TSubclassOf<UNF_TitleWidget> TitleWidgetClass;

	/** 타이틀 확정 후 이동할 레벨(기본값: L_Lobby). 비워 두면 이동하지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title")
	TSoftObjectPtr<UWorld> NextLevel;

	/** 타이틀 배경음(루프 설정은 사운드 에셋에서). */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Sound")
	TObjectPtr<USoundBase> TitleMusic;

	/** 키 입력 확정 시 재생할 효과음. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Sound")
	TObjectPtr<USoundBase> ConfirmSound;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Sound", meta = (ClampMin = "0.0"))
	float MusicFadeOutDuration = 1.0f;

	/**
	 * Steam 연동이 안 되어 있을 때 띄울 안내 창(기본값: WBP_SteamRequired).
	 * 이 폴더는 DefaultGame.ini의 DirectoriesToAlwaysCook에 들어 있어 패키지에 항상 포함된다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title")
	TSoftClassPtr<UUserWidget> SteamRequiredWidgetClass;

	UFUNCTION()
	void HandleTitleConfirmed();

	UFUNCTION()
	void HandleTitleTransitionFinished();

private:
	/** 기본 온라인 기능이 Steam이고 Steam에 로그인되어 있을 때만 true. 아니면 OutReason에 이유(로그용)를 적는다. */
	static bool IsSteamReadyForLobby(FString& OutReason);
	/** Steam 안내 창을 띄운다. 창을 못 띄우면 Windows 안내 창을 띄우고 바로 종료한다. */
	void ShowSteamRequiredNotice();
	/** 서버와 버전이 달라 접속이 거절되었을 때 안내 창을 띄운다. 창을 닫으면 종료한다. */
	void ShowVersionMismatchNotice();
	/**
	 * 종료 안내 창(SteamRequiredWidgetClass)을 띄운다. Message가 비어 있지 않으면 창의 문구를 이것으로 바꾼다.
	 * 창을 못 띄우면 Windows 안내 창(FallbackMessage)을 띄우고 바로 종료한다.
	 */
	void ShowQuitNotice(const FText& Message, const FText& FallbackMessage, const FText& FallbackTitle);
	/** 버전 불일치로 종료 안내를 띄웠으면 true. 이후 타이틀 진행(키 입력·Steam 확인)을 막는다. */
	bool bQuitNoticeShown = false;

	UPROPERTY(Transient)
	TObjectPtr<UNF_TitleWidget> TitleWidget;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicComponent;
};
