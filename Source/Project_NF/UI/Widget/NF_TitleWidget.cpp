#include "UI/Widget/NF_TitleWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/AudioComponent.h"
#include "Core/Audio/NF_AudioSubsystem.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

namespace NFTitle
{
	float FadeAlpha(const float Time, const float Duration)
	{
		return Duration <= KINDA_SMALL_NUMBER ? 1.0f : FMath::Clamp(Time / Duration, 0.0f, 1.0f);
	}

	template <typename T>
	void SetDefaultAsset(TSoftObjectPtr<T>& Asset, const TCHAR* Path)
	{
		if (Asset.IsNull())
		{
			Asset = TSoftObjectPtr<T>(FSoftObjectPath(Path));
		}
	}

	UTextBlock* MakeText(UWidgetTree* Tree, const FName Name, const FText& Text, const int32 Size,
		const FName Typeface, const int32 LetterSpacing, const FLinearColor& Color, UFont* FontObject = nullptr)
	{
		UTextBlock* Block = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Block->SetText(Text);
		Block->SetJustification(ETextJustify::Center);
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetVisibility(ESlateVisibility::HitTestInvisible);
		FSlateFontInfo Font = Block->GetFont();
		Font.Size = Size;
		// 별도 폰트는 기본 서체(첫 번째 Typeface)를 쓴다.
		if (IsValid(FontObject))
		{
			Font.FontObject = FontObject;
			Font.TypefaceFontName = NAME_None;
		}
		else
		{
			Font.TypefaceFontName = Typeface;
		}
		Font.LetterSpacing = LetterSpacing;
		Block->SetFont(Font);
		return Block;
	}

	void AddCentered(UVerticalBox* Box, UWidget* Child, const float BottomPadding = 0.0f)
	{
		if (UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(Child))
		{
			BoxSlot->SetHorizontalAlignment(HAlign_Center);
			BoxSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, BottomPadding));
		}
	}

	void AddFill(UOverlay* Root, UWidget* Child, const EHorizontalAlignment HAlign, const EVerticalAlignment VAlign)
	{
		if (UOverlaySlot* RootSlot = Root->AddChildToOverlay(Child))
		{
			RootSlot->SetHorizontalAlignment(HAlign);
			RootSlot->SetVerticalAlignment(VAlign);
		}
	}

	void SetOpacity(UWidget* Widget, const float Opacity)
	{
		if (IsValid(Widget))
		{
			Widget->SetRenderOpacity(Opacity);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Lifecycle

void UNF_TitleWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	ApplyDefaultAssets();
	BuildWidgetTree();
	SetIsFocusable(true);
}

void UNF_TitleWidget::ApplyDefaultAssets()
{
	NFTitle::SetDefaultAsset(LogoTexture, TEXT("/Game/ProjectNF/Dev/UI/Title/T_TitleLogo.T_TitleLogo"));
	NFTitle::SetDefaultAsset(SplashFont, TEXT("/Game/ProjectNF/Dev/Resource/Font/NeonSans_Font.NeonSans_Font"));
	NFTitle::SetDefaultAsset(SplashSound,
		TEXT("/Game/ProjectNF/Dev/Resource/Sound/UI/Gregor_Quendel_-_Designed_Sci-Fi_-_Gourd_Scramble.Gregor_Quendel_-_Designed_Sci-Fi_-_Gourd_Scramble"));
	NFTitle::SetDefaultAsset(EffectTexture, TEXT("/Game/ProjectNF/Dev/Resource/UI/Title/T_TitleEffect.T_TitleEffect"));
	NFTitle::SetDefaultAsset(EffectSound,
		TEXT("/Game/ProjectNF/Dev/Resource/Sound/UI/Gregor_Quendel_-_Designed_Sci-Fi_-_Tuner_Chaoswhip_02.Gregor_Quendel_-_Designed_Sci-Fi_-_Tuner_Chaoswhip_02"));
	NFTitle::SetDefaultAsset(AmbientSound, TEXT("/Game/ProjectNF/Dev/Resource/Sound/UI/ambientmain_0.ambientmain_0"));
	NFTitle::SetDefaultAsset(LogoGlitchMaterial, TEXT("/Game/ProjectNF/Dev/UI/Title/M_UI_TitleLogoGlitch.M_UI_TitleLogoGlitch"));
}

void UNF_TitleWidget::NativeConstruct()
{
	Super::NativeConstruct();
	TitleTime = 0.0f;
	EffectOpacityAtTitle = 0.0f;
	// 처음 등장하는 이펙트는 깨끗하게 보여 주고, 글리치는 로고가 나타날 때부터 건다.
	SetEffectAutoGlitch(false);
	SetLogoGlitchBoost(0.0f);
	EnterPhase(ENF_TitlePhase::Splash);
	StartCueSound(SplashSound);
	UpdateSplash();
}

void UNF_TitleWidget::NativeDestruct()
{
	StopCueSound();
	StopAmbientSound(0.0f);
	Super::NativeDestruct();
}

void UNF_TitleWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	PhaseTime += InDeltaTime;

	switch (Phase)
	{
	case ENF_TitlePhase::Splash:
		if (SplashFadeOutStart < 0.0f && IsCueHoldFinished(SplashFadeInDuration, SplashHoldDuration))
		{
			SplashFadeOutStart = PhaseTime;
		}
		UpdateSplash();
		if (SplashFadeOutStart >= 0.0f && PhaseTime >= SplashFadeOutStart + SplashFadeOutDuration + SplashGapDuration)
		{
			StopCueSound();
			EnterPhase(ENF_TitlePhase::Effect);
			StartCueSound(EffectSound);
			UpdateEffect();
		}
		break;

	case ENF_TitlePhase::Effect:
		UpdateEffect();
		if (IsCueHoldFinished(EffectFadeInDuration, EffectHoldDuration))
		{
			EnterTitle(false);
		}
		break;

	case ENF_TitlePhase::Title:
		TitleTime += InDeltaTime;
		UpdateTitle(1.0f);
		break;

	case ENF_TitlePhase::Outro:
		TitleTime += InDeltaTime;
		UpdateTitle(4.0f);
		NFTitle::SetOpacity(TitleRoot, 1.0f - NFTitle::FadeAlpha(PhaseTime, OutroDuration));
		NFTitle::SetOpacity(EffectImage, EffectOpacityAtOutro * (1.0f - NFTitle::FadeAlpha(PhaseTime, OutroDuration)));
		if (PhaseTime >= OutroDuration)
		{
			EnterPhase(ENF_TitlePhase::Done);
			OnTitleTransitionFinished.Broadcast();
		}
		break;

	default:
		break;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Phases

void UNF_TitleWidget::EnterPhase(const ENF_TitlePhase NewPhase)
{
	Phase = NewPhase;
	PhaseTime = 0.0f;
	SplashFadeOutStart = -1.0f;

	const bool bShowTitle = Phase == ENF_TitlePhase::Title || Phase == ENF_TitlePhase::Outro || Phase == ENF_TitlePhase::Done;
	const bool bShowEffect = Phase == ENF_TitlePhase::Effect || Phase == ENF_TitlePhase::Title || Phase == ENF_TitlePhase::Outro;

	if (IsValid(SplashRoot))
	{
		SplashRoot->SetVisibility(Phase == ENF_TitlePhase::Splash
			? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (IsValid(EffectImage))
	{
		EffectImage->SetVisibility(bShowEffect ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Phase == ENF_TitlePhase::Effect)
		{
			EffectImage->SetRenderOpacity(0.0f);
		}
	}
	if (IsValid(TitleRoot))
	{
		TitleRoot->SetVisibility(bShowTitle ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UNF_TitleWidget::EnterTitle(const bool bInstant)
{
	StopCueSound();
	EffectOpacityAtTitle = bInstant || !IsValid(EffectImage) ? 0.0f : EffectImage->GetRenderOpacity();
	EnterPhase(ENF_TitlePhase::Title);
	SetEffectAutoGlitch(true);
	StartAmbientSound();

	// 건너뛰기면 로고는 바로 보이고, Press Any Key는 곧이어 나타나게 한다.
	TitleTime = bInstant ? LogoFadeInDuration : 0.0f;
	NFTitle::SetOpacity(TitleRoot, 0.0f);
	UpdateTitle(1.0f);
}

float UNF_TitleWidget::GetPromptStartTime() const
{
	return LogoFadeInDuration + PromptDelay;
}

void UNF_TitleWidget::UpdateSplash()
{
	float Opacity = NFTitle::FadeAlpha(PhaseTime, SplashFadeInDuration);
	if (SplashFadeOutStart >= 0.0f)
	{
		Opacity = 1.0f - NFTitle::FadeAlpha(PhaseTime - SplashFadeOutStart, SplashFadeOutDuration);
	}
	NFTitle::SetOpacity(SplashRoot, Opacity);
}

void UNF_TitleWidget::UpdateEffect()
{
	NFTitle::SetOpacity(EffectImage, NFTitle::FadeAlpha(PhaseTime, EffectFadeInDuration));
}

void UNF_TitleWidget::SetLogoGlitchBoost(const float Boost)
{
	if (IsValid(LogoMaterial))
	{
		LogoMaterial->SetScalarParameterValue(TEXT("GlitchBoost"), Boost);
	}
	if (IsValid(EffectMaterial))
	{
		EffectMaterial->SetScalarParameterValue(TEXT("GlitchBoost"), Boost);
	}
}

void UNF_TitleWidget::SetEffectAutoGlitch(const bool bEnabled)
{
	if (IsValid(EffectMaterial))
	{
		EffectMaterial->SetScalarParameterValue(TEXT("AutoIntensity"), bEnabled ? EffectAutoGlitchIntensity : 0.0f);
	}
}

float UNF_TitleWidget::GetTitleEffectOpacity() const
{
	// 로고가 나타나는 동안 대기 불투명도까지 내려간 뒤 그대로 머문다. 움직임은 글리치 머티리얼이 맡는다.
	return FMath::Lerp(EffectOpacityAtTitle, EffectIdleOpacity, NFTitle::FadeAlpha(TitleTime, EffectFadeOutDuration));
}

void UNF_TitleWidget::UpdateTitle(const float BlinkSpeedMultiplier)
{
	if (Phase == ENF_TitlePhase::Title)
	{
		// 이펙트가 사라지는 동안 로고가 나타난다.
		NFTitle::SetOpacity(TitleRoot, NFTitle::FadeAlpha(TitleTime, LogoFadeInDuration));
		NFTitle::SetOpacity(EffectImage, GetTitleEffectOpacity());

		// 로고가 나타나기 시작할 때 잠깐 강하게 튄 뒤 잦아든다.
		const float EntryBoost = TitleTime < LogoEntryGlitchDuration
			? LogoEntryGlitchStrength * (1.0f - NFTitle::FadeAlpha(TitleTime, LogoEntryGlitchDuration))
			: 0.0f;
		SetLogoGlitchBoost(EntryBoost);
	}
	else if (Phase == ENF_TitlePhase::Outro)
	{
		// 사라지는 동안 글리치가 점점 세진다.
		SetLogoGlitchBoost(OutroGlitchStrength * NFTitle::FadeAlpha(PhaseTime, OutroDuration * 0.5f));
	}

	if (!IsValid(PressAnyKeyBlock))
	{
		return;
	}

	const float PromptTime = TitleTime - GetPromptStartTime();
	if (PromptTime < 0.0f)
	{
		PressAnyKeyBlock->SetRenderOpacity(0.0f);
		return;
	}

	// 처음 0.4초는 서서히 나타나고, 이후 0.15~1 사이를 오가며 깜빡인다.
	const float Appear = NFTitle::FadeAlpha(PromptTime, 0.4f);
	const float Wave = 0.5f + 0.5f * FMath::Cos(PromptTime * BlinkFrequency * BlinkSpeedMultiplier * UE_TWO_PI);
	PressAnyKeyBlock->SetRenderOpacity(Appear * FMath::Lerp(0.15f, 1.0f, Wave));
}

// ---------------------------------------------------------------------------------------------------------------------
// Sound

void UNF_TitleWidget::StartCueSound(const TSoftObjectPtr<USoundBase>& Sound)
{
	StopCueSound();
	bCueFinished = false;
	CueTimeout = 0.0f;

	USoundBase* SoundAsset = Sound.LoadSynchronous();
	if (!IsValid(SoundAsset))
	{
		return;
	}

	// 오디오 서브시스템(SFX·마스터 볼륨 적용)으로 재생한다. 위젯이 직접 정리하므로 자동 파괴하지 않는다.
	UNF_AudioSubsystem* Audio = UNF_AudioSubsystem::Get(this);
	CueAudio = Audio ? Audio->PlaySFX(SoundAsset, 1.0f, 1.0f, 0.0f, false) : nullptr;
	if (!IsValid(CueAudio))
	{
		return;
	}
	CueAudio->OnAudioFinished.AddDynamic(this, &ThisClass::HandleCueSoundFinished);

	const float Duration = SoundAsset->GetDuration();
	CueTimeout = Duration < INDEFINITELY_LOOPING_DURATION ? Duration + 0.5f : 0.0f;
}

void UNF_TitleWidget::StopCueSound()
{
	if (IsValid(CueAudio))
	{
		CueAudio->OnAudioFinished.RemoveAll(this);
		CueAudio->Stop();
	}
	CueAudio = nullptr;
}

void UNF_TitleWidget::HandleCueSoundFinished()
{
	bCueFinished = true;
}

bool UNF_TitleWidget::IsCueHoldFinished(const float FadeInDuration, const float FallbackHoldDuration) const
{
	if (PhaseTime < FadeInDuration)
	{
		return false;
	}
	if (bCueFinished)
	{
		return true;
	}
	if (IsValid(CueAudio))
	{
		return CueTimeout > 0.0f && PhaseTime >= CueTimeout;
	}
	return PhaseTime >= FadeInDuration + FallbackHoldDuration;
}

void UNF_TitleWidget::StartAmbientSound()
{
	if (IsValid(AmbientAudio))
	{
		return;
	}
	USoundBase* SoundAsset = AmbientSound.LoadSynchronous();
	if (!IsValid(SoundAsset))
	{
		return;
	}
	UNF_AudioSubsystem* Audio = UNF_AudioSubsystem::Get(this);
	AmbientAudio = Audio ? Audio->PlaySFX(SoundAsset, 1.0f, 1.0f, 0.0f, false) : nullptr;
	if (IsValid(AmbientAudio))
	{
		// 사운드 에셋에 루프가 꺼져 있어도 끝날 때마다 다시 재생한다.
		AmbientAudio->OnAudioFinished.AddDynamic(this, &ThisClass::HandleAmbientSoundFinished);
	}
}

void UNF_TitleWidget::StopAmbientSound(const float FadeOutDuration)
{
	if (!IsValid(AmbientAudio))
	{
		return;
	}
	AmbientAudio->OnAudioFinished.RemoveAll(this);
	if (FadeOutDuration > 0.0f)
	{
		AmbientAudio->FadeOut(FadeOutDuration, 0.0f);
	}
	else
	{
		AmbientAudio->Stop();
	}
	AmbientAudio = nullptr;
}

void UNF_TitleWidget::HandleAmbientSoundFinished()
{
	if (Phase == ENF_TitlePhase::Title && IsValid(AmbientAudio))
	{
		AmbientAudio->Play(0.0f);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Input

FReply UNF_TitleWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// Alt+Tab 등 보조키 단독 입력으로 넘어가지 않도록 한다.
	if (InKeyEvent.GetKey().IsModifierKey())
	{
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}
	return HandleAnyInput();
}

FReply UNF_TitleWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return HandleAnyInput();
}

FReply UNF_TitleWidget::NativeOnTouchStarted(const FGeometry& InGeometry, const FPointerEvent& InGestureEvent)
{
	return HandleAnyInput();
}

FReply UNF_TitleWidget::HandleAnyInput()
{
	ConfirmTitle();
	return FReply::Handled();
}

bool UNF_TitleWidget::ConfirmTitle()
{
	switch (Phase)
	{
	case ENF_TitlePhase::Splash:
	case ENF_TitlePhase::Effect:
		EnterTitle(true);
		return true;

	case ENF_TitlePhase::Title:
		// Press Any Key가 보이기 전 입력은 로고 페이드인만 끝낸다.
		if (TitleTime < GetPromptStartTime())
		{
			TitleTime = FMath::Max(GetPromptStartTime(), EffectFadeOutDuration);
			UpdateTitle(1.0f);
			return true;
		}
		EffectOpacityAtOutro = IsValid(EffectImage) ? EffectImage->GetRenderOpacity() : 0.0f;
		StopAmbientSound(OutroDuration);
		EnterPhase(ENF_TitlePhase::Outro);
		OnTitleConfirmed.Broadcast();
		return true;

	default:
		return false;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Layout

void UNF_TitleWidget::BuildWidgetTree()
{
	if (!WidgetTree)
	{
		return;
	}

	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("TitleRoot"));
	WidgetTree->RootWidget = Root;

	// 마우스 클릭을 받기 위해 배경은 Visible로 둔다.
	UBorder* Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetBrushColor(FLinearColor::Black);
	Background->SetVisibility(ESlateVisibility::Visible);
	NFTitle::AddFill(Root, Background, HAlign_Fill, VAlign_Fill);

	// 스플래시: Presented By / 팀명
	UVerticalBox* SplashBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SplashBox"));
	UFont* SplashFontObject = SplashFont.LoadSynchronous();
	NFTitle::AddCentered(SplashBox, NFTitle::MakeText(WidgetTree, TEXT("Txt_PresentedBy"), PresentedByText,
		64, TEXT("Regular"), 400, FLinearColor::White, SplashFontObject), 0.0f);
	NFTitle::AddCentered(SplashBox, NFTitle::MakeText(WidgetTree, TEXT("Txt_TeamName"), TeamNameText,
		400, TEXT("Bold"), 100, FLinearColor::White, SplashFontObject));
	NFTitle::AddFill(Root, SplashBox, HAlign_Center, VAlign_Center);
	SplashRoot = SplashBox;

	// 이펙트: 전체 화면 이미지(로고 아래에 깔려 로고와 교차 페이드된다)
	if (UTexture2D* Effect = EffectTexture.LoadSynchronous())
	{
		UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_Effect"));
		UMaterialInterface* GlitchMaterial = LogoGlitchMaterial.LoadSynchronous();
		if (IsValid(GlitchMaterial))
		{
			// 전체 화면이므로 여백 없이 그린다. 화면 밖으로 밀린 부분은 잘려도 된다.
			EffectMaterial = UMaterialInstanceDynamic::Create(GlitchMaterial, this);
			EffectMaterial->SetTextureParameterValue(TEXT("LogoTexture"), Effect);
			EffectMaterial->SetScalarParameterValue(TEXT("PadX"), 0.0f);
			EffectMaterial->SetScalarParameterValue(TEXT("PadY"), 0.0f);
			EffectMaterial->SetScalarParameterValue(TEXT("GlitchBoost"), 0.0f);
			// 발동 타이밍은 로고와 같게 두고, 깨지는 정도만 약하게 한다.
			for (const TCHAR* Param : { TEXT("MaxShift"), TEXT("RGBSplit"), TEXT("ScanlineStrength"), TEXT("NoiseStrength") })
			{
				const float Default = EffectMaterial->K2_GetScalarParameterValue(Param);
				EffectMaterial->SetScalarParameterValue(Param, Default * EffectGlitchScale);
			}
			EffectAutoGlitchIntensity = EffectMaterial->K2_GetScalarParameterValue(TEXT("AutoIntensity"));
			Image->SetBrushFromMaterial(EffectMaterial);
		}
		else
		{
			Image->SetBrushFromTexture(Effect, false);
		}
		Image->SetVisibility(ESlateVisibility::Collapsed);
		NFTitle::AddFill(Root, Image, HAlign_Fill, VAlign_Fill);
		EffectImage = Image;
	}

	// 타이틀: 로고 / Press Any Key
	UVerticalBox* TitleBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TitleBox"));
	UTexture2D* Logo = LogoTexture.LoadSynchronous();
	FIntPoint LogoSize = IsValid(Logo) ? FIntPoint(Logo->GetSizeX(), Logo->GetSizeY()) : FIntPoint::ZeroValue;
#if WITH_EDITORONLY_DATA
	// 에디터에서는 텍스처가 비동기 컴파일 중이면 임시 크기를 돌려주므로 원본 크기를 쓴다.
	if (IsValid(Logo) && Logo->Source.IsValid())
	{
		LogoSize = FIntPoint(Logo->Source.GetSizeX(), Logo->Source.GetSizeY());
	}
#endif
	if (IsValid(Logo) && LogoSize.X > 0 && LogoSize.Y > 0)
	{
		UImage* LogoImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_Logo"));
		const FVector2D LogoDrawSize(LogoWidth, LogoWidth * LogoSize.Y / LogoSize.X);
		FVector2D ImageSize = LogoDrawSize;
		FSlateBrush Brush;
		Brush.SetResourceObject(Logo);

		// 글리치 머티리얼이 있으면 로고 주변에 여백을 두고 머티리얼로 그린다.
		if (UMaterialInterface* GlitchMaterial = LogoGlitchMaterial.LoadSynchronous())
		{
			const FVector2D Pad(FMath::Clamp(LogoGlitchPadding.X, 0.0, 0.45), FMath::Clamp(LogoGlitchPadding.Y, 0.0, 0.45));
			LogoMaterial = UMaterialInstanceDynamic::Create(GlitchMaterial, this);
			LogoMaterial->SetTextureParameterValue(TEXT("LogoTexture"), Logo);
			LogoMaterial->SetScalarParameterValue(TEXT("PadX"), Pad.X);
			LogoMaterial->SetScalarParameterValue(TEXT("PadY"), Pad.Y);
			LogoMaterial->SetScalarParameterValue(TEXT("GlitchBoost"), 0.0f);
			ImageSize = LogoDrawSize / (FVector2D(1.0) - 2.0 * Pad);
			Brush.SetResourceObject(LogoMaterial);
		}
		Brush.ImageSize = ImageSize;
		LogoImage->SetBrush(Brush);
		LogoImage->SetVisibility(ESlateVisibility::HitTestInvisible);

		// 여백만큼 늘어난 높이를 빼서 Press Any Key 위치를 유지한다.
		const float ExtraBottom = static_cast<float>(ImageSize.Y - LogoDrawSize.Y) * 0.5f;
		NFTitle::AddCentered(TitleBox, LogoImage, FMath::Max(0.0f, 140.0f - ExtraBottom));
	}
	else
	{
		NFTitle::AddCentered(TitleBox, NFTitle::MakeText(WidgetTree, TEXT("Txt_FallbackTitle"), FallbackTitleText,
			96, TEXT("Bold"), 150, FLinearColor(0.92f, 0.89f, 0.84f)), 140.0f);
	}

	PressAnyKeyBlock = NFTitle::MakeText(WidgetTree, TEXT("Txt_PressAnyKey"), PressAnyKeyText,
		30, TEXT("Regular"), 300, FLinearColor::White);
	NFTitle::AddCentered(TitleBox, PressAnyKeyBlock);
	NFTitle::AddFill(Root, TitleBox, HAlign_Center, VAlign_Center);
	TitleRoot = TitleBox;
}
