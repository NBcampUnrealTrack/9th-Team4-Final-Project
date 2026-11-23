#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NF_LoadingScreenSubsystem.generated.h"

class SWidget;
class UUserWidget;

/**
 * 로딩 화면 표시/숨김만 담당한다. 언제 띄우고 닫을지는 호출하는 쪽이 정한다.
 *
 * 1) 맵 이동 중(LoadMap은 게임 스레드를 막는다): MoviePlayer로 별도 스레드에서 Slate 화면을 그린다.
 *    ShowOnNextMapLoad()로 예약해 두면 다음 PreLoadMap에서 시작된다. (에디터 PIE에서는 동작하지 않음)
 * 2) 맵 로드 이후 ~ 게임 시작 가능 시점: GameViewport 위에 오버레이를 올린다.
 *    ShowOverlay()/HideOverlay(). 안전 타임아웃이 지나면 자동으로 닫힌다.
 *
 * 데디서버에서는 생성되지 않는다.
 */
UCLASS()
class PROJECT_NF_API UNF_LoadingScreenSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 다음 맵 이동 시 이동 중 로딩 화면을 띄우고, 로드 후에도 오버레이를 유지한다. */
	void ShowOnNextMapLoad();

	/** ShowOnNextMapLoad 예약을 취소한다. */
	void CancelPendingShow();

	void ShowOverlay();
	void HideOverlay();

	bool IsOverlayVisible() const { return OverlayWidget.IsValid(); }

private:
	void HandlePreLoadMap(const FString& MapName);
	void HandlePostLoadMap(UWorld* LoadedWorld);
	bool HandleSafetyTimeout(float DeltaTime);

	TSharedRef<SWidget> BuildDefaultLoadingWidget() const;
	TSharedRef<SWidget> BuildOverlayWidget();

	bool bShowOnNextMapLoad = false;
	bool bShowOverlayAfterMapLoad = false;

	TSharedPtr<SWidget> OverlayWidget;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> OverlayUserWidget;

	FDelegateHandle PreLoadMapHandle;
	FDelegateHandle PostLoadMapHandle;
	FTSTicker::FDelegateHandle SafetyTimeoutHandle;
};
