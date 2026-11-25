#include "Core/Loading/NF_LoadingScreenSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "Core/Loading/NF_AssetLoadingSettings.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "MoviePlayer.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	// 다른 UI보다 항상 위에 그린다.
	constexpr int32 LoadingOverlayZOrder = 10000;
}

bool UNF_LoadingScreenSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

void UNF_LoadingScreenSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	PreLoadMapHandle = FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &ThisClass::HandlePreLoadMap);
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ThisClass::HandlePostLoadMap);
}

void UNF_LoadingScreenSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PreLoadMap.Remove(PreLoadMapHandle);
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
	HideOverlay();

	Super::Deinitialize();
}

void UNF_LoadingScreenSubsystem::ShowOnNextMapLoad()
{
	bShowOnNextMapLoad = true;
}

void UNF_LoadingScreenSubsystem::CancelPendingShow()
{
	bShowOnNextMapLoad = false;
	bShowOverlayAfterMapLoad = false;
}

void UNF_LoadingScreenSubsystem::HandlePreLoadMap(const FString& MapName)
{
	// LoadMap이 뷰포트 위젯을 모두 제거하므로 참조를 정리한다.
	HideOverlay();

	if (!bShowOnNextMapLoad)
	{
		return;
	}
	bShowOnNextMapLoad = false;
	bShowOverlayAfterMapLoad = true;

	// MoviePlayer는 패키지/Standalone에서만 동작한다. UMG는 별도 스레드에서 안전하지 않으므로 Slate만 사용한다.
	if (!GIsEditor && IsMoviePlayerEnabled() && GetMoviePlayer())
	{
		FLoadingScreenAttributes Attributes;
		Attributes.bAutoCompleteWhenLoadingCompletes = true;
		Attributes.bAllowEngineTick = false;
		Attributes.MinimumLoadingScreenDisplayTime = 0.0f;
		Attributes.WidgetLoadingScreen = BuildDefaultLoadingWidget();
		GetMoviePlayer()->SetupLoadingScreen(Attributes);
	}
}

void UNF_LoadingScreenSubsystem::HandlePostLoadMap(UWorld* LoadedWorld)
{
	if (!bShowOverlayAfterMapLoad)
	{
		return;
	}
	bShowOverlayAfterMapLoad = false;

	// 이동 중 화면이 끝난 직후 맵이 그대로 보이지 않도록, 게임 시작 판정 전까지 오버레이로 가린다.
	ShowOverlay();
}

void UNF_LoadingScreenSubsystem::ShowOverlay()
{
	if (OverlayWidget.IsValid())
	{
		return;
	}

	UGameInstance* GameInstance = GetGameInstance();
	UGameViewportClient* ViewportClient = GameInstance ? GameInstance->GetGameViewportClient() : nullptr;
	if (!ViewportClient)
	{
		return;
	}

	OverlayWidget = BuildOverlayWidget();
	ViewportClient->AddViewportWidgetContent(OverlayWidget.ToSharedRef(), LoadingOverlayZOrder);

	const UNF_AssetLoadingSettings* Settings = GetDefault<UNF_AssetLoadingSettings>();
	const float Timeout = Settings ? Settings->LoadingScreenSafetyTimeout : 120.0f;
	FTSTicker::GetCoreTicker().RemoveTicker(SafetyTimeoutHandle);
	SafetyTimeoutHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &ThisClass::HandleSafetyTimeout), Timeout);
}

void UNF_LoadingScreenSubsystem::HideOverlay()
{
	FTSTicker::GetCoreTicker().RemoveTicker(SafetyTimeoutHandle);
	SafetyTimeoutHandle.Reset();

	if (OverlayWidget.IsValid())
	{
		UGameInstance* GameInstance = GetGameInstance();
		if (UGameViewportClient* ViewportClient = GameInstance ? GameInstance->GetGameViewportClient() : nullptr)
		{
			ViewportClient->RemoveViewportWidgetContent(OverlayWidget.ToSharedRef());
		}
	}

	OverlayWidget.Reset();
	OverlayUserWidget = nullptr;
}

bool UNF_LoadingScreenSubsystem::HandleSafetyTimeout(float DeltaTime)
{
	UE_LOG(LogTemp, Warning, TEXT("[Loading] Loading screen safety timeout reached; hiding overlay."));
	SafetyTimeoutHandle.Reset();
	HideOverlay();
	return false;
}

TSharedRef<SWidget> UNF_LoadingScreenSubsystem::BuildDefaultLoadingWidget() const
{
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor::Black)
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(48.0f))
		[
			SNew(STextBlock)
			.Text(NSLOCTEXT("NF_Loading", "Loading", "Loading..."))
			.ColorAndOpacity(FLinearColor::White)
		];
}

TSharedRef<SWidget> UNF_LoadingScreenSubsystem::BuildOverlayWidget()
{
	const UNF_AssetLoadingSettings* Settings = GetDefault<UNF_AssetLoadingSettings>();
	if (Settings && !Settings->LoadingScreenWidgetClass.IsNull())
	{
		// 로딩 화면 위젯 클래스는 Global 범위 매니페스트에 넣어 두면 여기서 디스크 로드가 발생하지 않는다.
		if (UClass* WidgetClass = Settings->LoadingScreenWidgetClass.LoadSynchronous())
		{
			OverlayUserWidget = CreateWidget<UUserWidget>(GetGameInstance(), WidgetClass);
			if (OverlayUserWidget)
			{
				return OverlayUserWidget->TakeWidget();
			}
		}
	}

	return BuildDefaultLoadingWidget();
}
