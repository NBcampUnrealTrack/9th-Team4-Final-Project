#include "UI/Widget/NF_LobbyStartMatchWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Core/Lobby/NF_LobbyCameraDirector.h"
#include "Core/Match/Lobby/NF_MatchLobbyPlayerController.h"
#include "EngineUtils.h"
#include "Engine/LocalPlayer.h"
#include "UI/SubSystem/NF_UIManagerSubsystem.h"
#include "UI/Widget/NF_MatchmakingWidget.h"

void UNF_LobbyStartMatchWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildWidgetTree();
	if (StartButton)
	{
		StartButton->OnClicked.AddDynamic(this, &ThisClass::HandleStartClicked);
	}
}

void UNF_LobbyStartMatchWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ElapsedTime = 0.0f;
	bClicked = false;
	if (StartButton)
	{
		StartButton->SetRenderOpacity(0.0f);
	}
}

void UNF_LobbyStartMatchWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	ElapsedTime += InDeltaTime;
	if (StartButton)
	{
		const float Alpha = FadeInDuration <= KINDA_SMALL_NUMBER ? 1.0f : FMath::Clamp(ElapsedTime / FadeInDuration, 0.0f, 1.0f);
		StartButton->SetRenderOpacity(Alpha);
	}
}

void UNF_LobbyStartMatchWidget::HandleStartClicked()
{
	if (bClicked)
	{
		return;
	}
	bClicked = true;

	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	UNF_UIManagerSubsystem* UIManager = IsValid(LocalPlayer)
		? LocalPlayer->GetSubsystem<UNF_UIManagerSubsystem>() : nullptr;

	// 매칭 로비 컨트롤러면 그쪽에서 띄워 상태를 관리하게 하고, 아니면 직접 띄운다.
	UNF_MatchmakingWidget* MatchmakingWidget = nullptr;
	if (ANF_MatchLobbyPlayerController* LobbyController = Cast<ANF_MatchLobbyPlayerController>(GetOwningPlayer()))
	{
		MatchmakingWidget = LobbyController->ShowMatchmakingScreen();
	}
	else if (IsValid(UIManager))
	{
		MatchmakingWidget = Cast<UNF_MatchmakingWidget>(
			UIManager->PushScreen(UNF_MatchmakingWidget::StaticClass(), ENF_ScreenInputMode::GameAndUI));
	}

	// 로비 연출 액터에 알려 배경음을 매칭용으로 바꾸고, 매칭 UI의 시작/취소에 배경음 전환을 연결한다.
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ANF_LobbyCameraDirector> It(World); It; ++It)
		{
			It->HandleMatchmakingOpened(MatchmakingWidget);
			break;
		}
	}

	if (IsValid(UIManager))
	{
		UIManager->RemoveWidget(this);
	}
}

void UNF_LobbyStartMatchWidget::BuildWidgetTree()
{
	if (!WidgetTree)
	{
		return;
	}

	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	USizeBox* ButtonSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("StartButtonSize"));
	ButtonSize->SetWidthOverride(360.0f);
	ButtonSize->SetHeightOverride(72.0f);
	if (UOverlaySlot* SizeSlot = Root->AddChildToOverlay(ButtonSize))
	{
		SizeSlot->SetHorizontalAlignment(HAlign_Center);
		SizeSlot->SetVerticalAlignment(VAlign_Bottom);
		SizeSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 110.0f));
	}

	StartButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("StartMatchButton"));
	StartButton->SetBackgroundColor(FLinearColor(0.08f, 0.38f, 0.75f, 1.0f));
	ButtonSize->SetContent(StartButton);

	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StartMatchLabel"));
	Label->SetText(ButtonText);
	Label->SetJustification(ETextJustify::Center);
	Label->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	FSlateFontInfo Font = Label->GetFont();
	Font.Size = 24;
	Font.TypefaceFontName = TEXT("Bold");
	Label->SetFont(Font);
	StartButton->AddChild(Label);
	if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(Label->Slot))
	{
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
}
