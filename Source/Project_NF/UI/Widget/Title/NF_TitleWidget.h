#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_TitleWidget.generated.h"

class UAudioComponent;
class UFont;
class UImage;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USoundBase;
class UTextBlock;
class UTexture2D;
class UWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNF_TitleWidgetEvent);

UENUM()
enum class ENF_TitlePhase : uint8
{
	Splash,
	Effect,
	Title,
	Outro,
	Done
};

/**
 * WBP 없이 동작하는 타이틀 화면.
 *  1. Splash : 검은 화면에 "Presented By <팀명>" + SplashSound. 사운드가 끝나면 사라진다.
 *  2. Effect : 전체 화면 이펙트 이미지가 빠르게 나타나며 EffectSound 재생. 사운드가 끝나면 Title로 넘어간다.
 *  3. Title  : 이펙트가 사라지면서 로고가 나타나고, AmbientSound가 반복 재생된다. 이후 "Press Any Key"가 깜빡인다.
 *  4. Outro  : 키 입력 시 화면과 배경음이 페이드아웃된 뒤 레벨 이동을 요청한다.
 * Splash/Effect 중 입력은 바로 Title로 건너뛴다.
 */
UCLASS()
class PROJECT_NF_API UNF_TitleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 타이틀에서 키 입력이 확정된 순간(효과음/BGM 페이드 시점). */
	UPROPERTY(BlueprintAssignable, Category = "NF|Title")
	FNF_TitleWidgetEvent OnTitleConfirmed;

	/** 페이드아웃이 끝난 순간(레벨 이동 시점). */
	UPROPERTY(BlueprintAssignable, Category = "NF|Title")
	FNF_TitleWidgetEvent OnTitleTransitionFinished;

	/** Splash/Effect 중이면 Title로 건너뛰고, Title 중이면 확정한다. 처리했으면 true. */
	UFUNCTION(BlueprintCallable, Category = "NF|Title")
	bool ConfirmTitle();

	UFUNCTION(BlueprintPure, Category = "NF|Title")
	bool IsConfirmed() const { return Phase == ENF_TitlePhase::Outro || Phase == ENF_TitlePhase::Done; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnTouchStarted(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent) override;

	// ---------- Splash ----------
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Splash")
	FText PresentedByText = NSLOCTEXT("NFTitle", "PresentedBy", "Presented By");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Splash")
	FText TeamNameText = NSLOCTEXT("NFTitle", "TeamName", "TBD");

	/** 스플래시 글자 폰트. 비워 두면 NeonSans_Font를 쓴다. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Splash")
	TSoftObjectPtr<UFont> SplashFont;

	/** 스플래시와 함께 재생할 사운드. 비워 두면 Gourd Scramble을 쓴다. 끝나면 스플래시가 사라진다. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Splash")
	TSoftObjectPtr<USoundBase> SplashSound;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Splash", meta = (ClampMin = "0.0"))
	float SplashFadeInDuration = 1.0f;

	/** 사운드를 재생하지 못했을 때 글자를 유지하는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Splash", meta = (ClampMin = "0.0"))
	float SplashHoldDuration = 1.8f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Splash", meta = (ClampMin = "0.0"))
	float SplashFadeOutDuration = 0.6f;

	/** 스플래시가 사라진 뒤 이펙트가 나오기 전까지의 검은 화면 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Splash", meta = (ClampMin = "0.0"))
	float SplashGapDuration = 0.2f;

	// ---------- Effect ----------
	/** 로고 직전에 전체 화면으로 보여 줄 이미지. 비워 두면 T_TitleEffect를 쓴다. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Effect")
	TSoftObjectPtr<UTexture2D> EffectTexture;

	/** 이펙트와 함께 재생할 사운드. 비워 두면 Tuner Chaoswhip 02를 쓴다. 끝나면 로고로 넘어간다. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Effect")
	TSoftObjectPtr<USoundBase> EffectSound;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Effect", meta = (ClampMin = "0.0"))
	float EffectFadeInDuration = 0.25f;

	/** 사운드를 재생하지 못했을 때 이펙트를 유지하는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Effect", meta = (ClampMin = "0.0"))
	float EffectHoldDuration = 1.2f;

	/** 로고가 나타나는 동안 이펙트가 사라지는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Effect", meta = (ClampMin = "0.0"))
	float EffectFadeOutDuration = 1.2f;

	/** 로고가 나타난 뒤 이펙트가 머무는 불투명도. 이 상태에서 로고와 같은 글리치가 걸린다. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Effect", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float EffectIdleOpacity = 0.6f;

	/**
	 * 이펙트 이미지 글리치 세기 배율(로고 대비). 줄 밀림 폭·색 분리·스캔라인·노이즈에 곱한다.
	 * 발동 타이밍은 로고와 같다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Effect", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float EffectGlitchScale = 0.4f;

	// ---------- Title ----------
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Logo")
	TSoftObjectPtr<UTexture2D> LogoTexture;

	/** 1080p 기준 로고 가로 크기. 세로는 텍스처 비율을 따른다. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Logo", meta = (ClampMin = "1.0"))
	float LogoWidth = 1400.0f;

	/** 로고 텍스처가 없을 때 대신 보여 줄 글자. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Logo")
	FText FallbackTitleText = NSLOCTEXT("NFTitle", "GameTitle", "PROJECT BELLEROPHON");

	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Logo", meta = (ClampMin = "0.0"))
	float LogoFadeInDuration = 1.2f;

	/**
	 * 로고에 씌울 글리치 UI 머티리얼. 비워 두면 M_UI_TitleLogoGlitch를 쓰고, 없으면 텍스처를 그대로 그린다.
	 * 머티리얼은 LogoTexture(텍스처), GlitchBoost, PadX, PadY 파라미터를 받는다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Logo|Glitch")
	TSoftObjectPtr<UMaterialInterface> LogoGlitchMaterial;

	/** 글리치로 밀린 부분이 잘리지 않도록 로고 주변에 둘 여백(이미지 크기 대비 비율, 한쪽 기준). */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Logo|Glitch")
	FVector2D LogoGlitchPadding = FVector2D(0.03, 0.12);

	/** 로고가 나타나기 시작할 때 걸리는 글리치 세기(0~1)와 지속 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Logo|Glitch", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LogoEntryGlitchStrength = 0.8f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Logo|Glitch", meta = (ClampMin = "0.0"))
	float LogoEntryGlitchDuration = 0.6f;

	/** 키 입력 후 사라질 때 걸리는 글리치 최대 세기(0~1). */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Logo|Glitch", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OutroGlitchStrength = 1.0f;

	/** 로고가 나타날 때부터 키 입력 전까지 반복 재생할 배경음. 비워 두면 ambientmain_0을 쓴다. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Logo")
	TSoftObjectPtr<USoundBase> AmbientSound;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Prompt")
	FText PressAnyKeyText = NSLOCTEXT("NFTitle", "PressAnyKey", "Press Any Key");

	/** 로고가 다 나타난 뒤 Press Any Key가 나오기까지의 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Prompt", meta = (ClampMin = "0.0"))
	float PromptDelay = 0.3f;

	/** 깜빡임 횟수(초당). 확정 후에는 4배로 빨라진다. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Prompt", meta = (ClampMin = "0.1"))
	float BlinkFrequency = 0.8f;

	/** 키 입력 후 화면과 배경음이 사라지는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Title|Outro", meta = (ClampMin = "0.05"))
	float OutroDuration = 0.8f;

private:
	void ApplyDefaultAssets();
	void BuildWidgetTree();
	void EnterPhase(ENF_TitlePhase NewPhase);
	void EnterTitle(bool bInstant);
	void UpdateSplash();
	void UpdateEffect();
	void UpdateTitle(float BlinkSpeedMultiplier);
	FReply HandleAnyInput();
	float GetPromptStartTime() const;

	/** Splash/Effect 단계의 일회성 사운드. 한 번에 하나만 재생한다. */
	void StartCueSound(const TSoftObjectPtr<USoundBase>& Sound);
	void StopCueSound();
	/** 페이드인이 끝났고, 사운드가 끝났거나(없으면 FallbackHold가 지났으면) true. */
	bool IsCueHoldFinished(float FadeInDuration, float FallbackHoldDuration) const;

	void StartAmbientSound();
	void StopAmbientSound(float FadeOutDuration);

	UFUNCTION()
	void HandleCueSoundFinished();

	UFUNCTION()
	void HandleAmbientSoundFinished();

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> CueAudio;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> AmbientAudio;

	bool bCueFinished = false;

	/** 사운드 종료 이벤트가 오지 않을 때를 대비한 최대 대기 시간(사운드 길이 + 여유). */
	float CueTimeout = 0.0f;

	/** 현재 단계의 페이드아웃을 시작한 PhaseTime. 음수면 아직 시작 전. */
	float SplashFadeOutStart = -1.0f;

	/** Title 진입 순간의 이펙트 불투명도. 여기서부터 0으로 사라진다. */
	float EffectOpacityAtTitle = 0.0f;

	/** 키 입력 순간의 이펙트 불투명도. Outro 동안 여기서부터 0으로 사라진다. */
	float EffectOpacityAtOutro = 0.0f;

	/** Title 단계의 이펙트 불투명도(대기 불투명도까지 내려간 뒤 유지). */
	float GetTitleEffectOpacity() const;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> SplashRoot;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> EffectImage;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> TitleRoot;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PressAnyKeyBlock;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LogoMaterial;

	/** 이펙트 이미지에 씌운 글리치 머티리얼. 로고와 같은 머티리얼이라 자동 글리치가 동시에 튄다. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> EffectMaterial;

	/** 글리치 머티리얼의 기본 자동 글리치 세기. 이펙트는 로고가 나타나기 전까지 이를 꺼 둔다. */
	float EffectAutoGlitchIntensity = 0.0f;

	/** 로고·이펙트 글리치 머티리얼의 GlitchBoost를 갱신한다(머티리얼 자체의 간헐적 글리치와 별개). */
	void SetLogoGlitchBoost(float Boost);

	/** 이펙트의 자동 글리치를 켜고 끈다. */
	void SetEffectAutoGlitch(bool bEnabled);

	ENF_TitlePhase Phase = ENF_TitlePhase::Splash;
	float PhaseTime = 0.0f;

	/** Title 단계에 들어온 뒤 누적 시간. 페이드아웃 중에도 깜빡임을 이어가기 위해 따로 둔다. */
	float TitleTime = 0.0f;
};
