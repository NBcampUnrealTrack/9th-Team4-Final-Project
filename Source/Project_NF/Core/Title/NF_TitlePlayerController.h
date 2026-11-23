#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "NF_TitlePlayerController.generated.h"

class UAudioComponent;
class USoundBase;
class UNF_TitleWidget;

/**
 * 타이틀 화면을 띄우고, "아무 키나 누르기"가 확정되면 다음 레벨로 이동한다.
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

	UFUNCTION()
	void HandleTitleConfirmed();

	UFUNCTION()
	void HandleTitleTransitionFinished();

private:
	UPROPERTY(Transient)
	TObjectPtr<UNF_TitleWidget> TitleWidget;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicComponent;
};
