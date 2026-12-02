#include "UI/Widget/NF_LobbyStartMatchWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Core/Lobby/NF_LobbyCameraDirector.h"
#include "Core/Match/Lobby/NF_MatchLobbyPlayerController.h"
#include "Core/Match/NF_MatchSettings.h"
#include "Project_NF.h"
#include "EngineUtils.h"
#include "Engine/LocalPlayer.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketConfigDataAsset.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketSettings.h"
#include "UI/SubSystem/NF_UIManagerSubsystem.h"
#include "UI/Widget/NF_MatchmakingWidget.h"
#include "UI/Widget/NF_TrinketCustomizeWidget.h"

TSubclassOf<UNF_LobbyStartMatchWidget> UNF_LobbyStartMatchWidget::ResolveWidgetClass()
{
	const UNF_MatchSettings* Settings = GetDefault<UNF_MatchSettings>();
	if (Settings && !Settings->LobbyStartWidgetClass.IsNull())
	{
		if (UClass* Loaded = Settings->LobbyStartWidgetClass.LoadSynchronous())
		{
			return Loaded;
		}
		UE_LOG(LogProject_NF, Warning, TEXT("[Lobby] LobbyStartWidgetClass '%s' could not be loaded. Using the native widget."),
			*Settings->LobbyStartWidgetClass.ToString());
	}
	return StaticClass();
}

void UNF_LobbyStartMatchWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// WBP 자식 클래스는 디자이너 트리가 이미 있다. 순수 C++ 클래스일 때만 코드로 만든다.
	if (!WidgetTree || !WidgetTree->RootWidget)
	{
		BuildWidgetTree();
	}
	if (StartButtonText)
	{
		StartButtonText->SetText(ButtonText);
	}
	if (CustomizeButtonLabel)
	{
		CustomizeButtonLabel->SetText(CustomizeButtonText);
	}
	if (StartButton)
	{
		StartButton->OnClicked.AddDynamic(this, &ThisClass::HandleStartClicked);
	}
	if (SettingsButton)
	{
		SettingsButton->OnClicked.AddDynamic(this, &ThisClass::HandleSettingsClicked);
		if (!Cast<ANF_MatchLobbyPlayerController>(GetOwningPlayer()))
		{
			SettingsButton->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (CustomizeButton)
	{
		CustomizeButton->OnClicked.AddDynamic(this, &ThisClass::HandleCustomizeClicked);

		// 커스터마이징할 무기가 설정돼 있을 때만 버튼을 보여 준다.
		const UNF_TrinketConfigDataAsset* TrinketConfig = UNF_TrinketSettings::LoadTrinketConfig();
		const bool bHasCustomization = IsValid(TrinketConfig) && TrinketConfig->PreviewWeapons.Num() > 0;
		if (UWidget* CustomizeSize = CustomizeButton->GetParent())
		{
			CustomizeSize->SetVisibility(bHasCustomization ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		}
	}
}

void UNF_LobbyStartMatchWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ElapsedTime = 0.0f;
	bClicked = false;
	if (ButtonRow)
	{
		ButtonRow->SetRenderOpacity(0.0f);
	}
}

void UNF_LobbyStartMatchWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	ElapsedTime += InDeltaTime;
	if (ButtonRow)
	{
		const float Alpha = FadeInDuration <= KINDA_SMALL_NUMBER ? 1.0f : FMath::Clamp(ElapsedTime / FadeInDuration, 0.0f, 1.0f);
		ButtonRow->SetRenderOpacity(Alpha);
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
			UIManager->PushScreen(UNF_MatchmakingWidget::ResolveWidgetClass(), ENF_ScreenInputMode::GameAndUI));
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

	// 로비의 "매칭 시작"은 매칭 화면을 여는 동시에 대기열에도 들어간다(같은 버튼을 두 번 누르지 않게).
	if (IsValid(MatchmakingWidget))
	{
		MatchmakingWidget->RequestStartMatchmaking();
	}

	if (IsValid(UIManager))
	{
		UIManager->RemoveWidget(this);
	}
}

void UNF_LobbyStartMatchWidget::HandleSettingsClicked()
{
	if (ANF_MatchLobbyPlayerController* LobbyController = Cast<ANF_MatchLobbyPlayerController>(GetOwningPlayer()))
	{
		LobbyController->OpenOptions();
	}
}

void UNF_LobbyStartMatchWidget::HandleCustomizeClicked()
{
	if (bClicked)
	{
		return;
	}

	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	UNF_UIManagerSubsystem* UIManager = IsValid(LocalPlayer)
		? LocalPlayer->GetSubsystem<UNF_UIManagerSubsystem>() : nullptr;
	if (IsValid(UIManager) == false)
	{
		return;
	}

	// 나가기 버튼으로만 닫히게 한다(카메라·화면 복원을 위젯이 직접 처리).
	UNF_TrinketCustomizeWidget* CustomizeWidget = Cast<UNF_TrinketCustomizeWidget>(
		UIManager->PushScreen(UNF_TrinketCustomizeWidget::ResolveWidgetClass(), ENF_ScreenInputMode::GameAndUI, false));
	if (IsValid(CustomizeWidget))
	{
		CustomizeWidget->SetReturnWidget(this);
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

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ButtonRow"));
	if (UOverlaySlot* RowSlot = Root->AddChildToOverlay(Row))
	{
		RowSlot->SetHorizontalAlignment(HAlign_Center);
		RowSlot->SetVerticalAlignment(VAlign_Bottom);
		RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 110.0f));
	}
	ButtonRow = Row;

	StartButton = AddRowButton(Row, ButtonText, TEXT("StartMatchButton"), FLinearColor(0.08f, 0.38f, 0.75f, 1.0f), 0.0f);
	CustomizeButton = AddRowButton(Row, CustomizeButtonText, TEXT("CustomizeButton"), FLinearColor(0.12f, 0.16f, 0.26f, 1.0f), 24.0f);
}

UButton* UNF_LobbyStartMatchWidget::AddRowButton(UHorizontalBox* Row, const FText& Text, const FName Name,
	const FLinearColor& Color, const float LeftPadding)
{
	USizeBox* ButtonSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ButtonSize->SetWidthOverride(360.0f);
	ButtonSize->SetHeightOverride(72.0f);
	if (UHorizontalBoxSlot* SizeSlot = Row->AddChildToHorizontalBox(ButtonSize))
	{
		SizeSlot->SetPadding(FMargin(LeftPadding, 0.0f, 0.0f, 0.0f));
	}

	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
	Button->SetBackgroundColor(Color);
	ButtonSize->SetContent(Button);

	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Label->SetText(Text);
	Label->SetJustification(ETextJustify::Center);
	Label->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	FSlateFontInfo Font = Label->GetFont();
	Font.Size = 24;
	Font.TypefaceFontName = TEXT("Bold");
	Label->SetFont(Font);
	Button->AddChild(Label);
	if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(Label->Slot))
	{
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
	return Button;
}
