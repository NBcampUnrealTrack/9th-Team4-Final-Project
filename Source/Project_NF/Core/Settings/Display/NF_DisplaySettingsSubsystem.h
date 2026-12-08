#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "GenericPlatform/GenericWindow.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NF_DisplaySettingsSubsystem.generated.h"

class UGameUserSettings;

/**
 * 해상도/창 모드/FPS 제한을 관리하는 로컬 전용 서브시스템.
 * UGameUserSettings 직접 접근은 이 클래스에서만 한다.
 * FPS가 "자동"이면 게임 시작 시 게임 창이 있는 모니터의 주사율로 FPS 제한을 맞춘다.
 */
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_DisplaySettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintPure, Category = "NF|Display", meta = (WorldContext = "WorldContextObject"))
	static UNF_DisplaySettingsSubsystem* Get(const UObject* WorldContextObject);

	// ---------- 해상도 / 창 모드 ----------
	const TArray<FIntPoint>& GetSupportedResolutions() const { return SupportedResolutions; }

	UFUNCTION(BlueprintPure, Category = "NF|Display")
	FIntPoint GetScreenResolution() const;

	EWindowMode::Type GetWindowMode() const;

	/** 해상도/창 모드를 임시 적용한다. ConfirmDisplay 전까지 RevertDisplay로 이전 값을 복원할 수 있다. */
	bool ApplyDisplay(FIntPoint Resolution, EWindowMode::Type WindowMode);

	/** 임시 적용한 화면 설정을 확정하고 저장한다. */
	bool ConfirmDisplay();

	/** 임시 적용한 화면 설정을 이전 값으로 되돌린다. */
	bool RevertDisplay();

	UFUNCTION(BlueprintPure, Category = "NF|Display")
	bool IsDisplayPending() const { return bDisplayPending; }

	// ---------- FPS ----------
	/** 현재 FPS 제한. 0이면 무제한. */
	UFUNCTION(BlueprintPure, Category = "NF|Display|FrameRate")
	float GetFrameRateLimit() const;

	/** 사용자가 고른 FPS 제한을 적용하고 저장한다. 자동 모드는 해제된다. 0이면 무제한. */
	UFUNCTION(BlueprintCallable, Category = "NF|Display|FrameRate")
	void SetFrameRateLimit(float InFrameRateLimit);

	/** 자동 모드(모니터 주사율)로 전환하고 즉시 적용한다. */
	UFUNCTION(BlueprintCallable, Category = "NF|Display|FrameRate")
	void SetAutoFrameRate();

	UFUNCTION(BlueprintPure, Category = "NF|Display|FrameRate")
	bool IsAutoFrameRate() const { return bAutoFrameRate; }

	/** 게임 창이 있는 모니터(없으면 주 모니터)의 현재 주사율. 알 수 없으면 0. */
	UFUNCTION(BlueprintPure, Category = "NF|Display|FrameRate")
	int32 GetMonitorRefreshRate() const;

	// ---------- 그래픽 품질 ----------
	/** 현재 전체 품질 단계(엔진 Scalability: 0 Low ~ 4 Cinematic). 항목별로 다르게 설정돼 있으면 -1. */
	UFUNCTION(BlueprintPure, Category = "NF|Display|Quality")
	int32 GetGraphicsQualityLevel() const;

	/** 전체 품질 단계를 바로 적용하고 저장한다. 해상도 확인 대기 중이면 false. */
	UFUNCTION(BlueprintCallable, Category = "NF|Display|Quality")
	bool SetGraphicsQualityLevel(int32 Level);

private:
	UGameUserSettings* GetSettings() const;
	bool CanChangeDisplaySettings() const;
	bool HandleStartupTick(float DeltaTime);
	void ApplyMonitorFrameRate();
	void SaveFrameRateMode() const;

	TArray<FIntPoint> SupportedResolutions;
	FIntPoint PreviousResolution = FIntPoint::ZeroValue;
	EWindowMode::Type PreviousWindowMode = EWindowMode::Fullscreen;
	bool bDisplayPending = false;
	bool bAutoFrameRate = true;
	FTSTicker::FDelegateHandle StartupTickerHandle;
};
