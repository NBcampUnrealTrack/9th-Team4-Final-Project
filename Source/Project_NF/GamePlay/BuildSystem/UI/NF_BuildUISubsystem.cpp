#include "NF_BuildUISubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Subsystems/SubsystemCollection.h"
#include "UI/SubSystem/NF_ViewModelSubsystem.h"
#include "UI/ViewModel/BuildShop/NF_BuildShopViewModel.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GamePlay/BuildSystem/Player/NF_BuildComponent.h"
#include "UI/SubSystem/NF_UIManagerSubsystem.h"
#include "GamePlay/BuildSystem/GamePlay/BuildShop/NF_BuildShopZone.h"
#include "GamePlay/BuildSystem/UI/NF_BuildUISubsystem.h"
#include "INotifyFieldValueChanged.h"
#include "InputCoreTypes.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"

void UNF_BuildUISubSystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UNF_UIManagerSubsystem>();
	Collection.InitializeDependency<UNF_ViewModelSubsystem>();
	ShopViewModel = NewObject<UNF_BuildShopViewModel>(this);
	ShopViewModel->OnBuildSourceChanged.AddUObject(this, &ThisClass::SetObservedBuild);
	GetLocalPlayer()->GetSubsystem<UNF_ViewModelSubsystem>()->RegisterViewModel(ShopViewModel);
	WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddUObject(this, &ThisClass::HandleWorldCleanup);
}

void UNF_BuildUISubSystem::ConfigureScreen(TSubclassOf<UNF_BuildShopScreen> InScreenClass)
{
	if (ScreenClass != InScreenClass)
	{
		CloseScreen();
		ScreenClass = InScreenClass;
	}

	RefreshScreen();
}

void UNF_BuildUISubSystem::SetObservedBuild(UNF_BuildComponent* NewBuild)
{
	if (ObservedBuild.Get() == NewBuild && !ObservedBuild.IsStale())
	{
		return;
	}

	CloseScreen();
	if (UNF_BuildComponent* PreviousBuild = ObservedBuild.Get())
	{
		PreviousBuild->OnBuildShopStateChanged.RemoveDynamic(this, &ThisClass::HandleShopStateChanged);
	}

	ObservedBuild = NewBuild;
	BoundWorld = NewBuild ? NewBuild->GetWorld() : nullptr;
	if (NewBuild)
	{
		NewBuild->OnBuildShopStateChanged.AddUniqueDynamic(this, &ThisClass::HandleShopStateChanged);
	}
	RefreshScreen();
}

void UNF_BuildUISubSystem::HandleShopStateChanged(ENF_BuildShopUIState State)
{
	if (State == ENF_BuildShopUIState::BuildClosed)
	{
		CloseScreen();
		return;
	}

	RefreshScreen();
}

void UNF_BuildUISubSystem::RefreshScreen()
{
	UNF_BuildComponent* Build = ObservedBuild.Get();

	if (!IsValid(Build) || !IsValid(Build->GetCurrentShop()))
	{
		CloseScreen();
		return;
	}

	if (!ScreenClass || !IsValid(ShopViewModel.Get()))
	{
		return;
	}

	if (IsValid(Screen) && Screen-> GetParent() != nullptr)
	{
		return;
	}

	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UNF_UIManagerSubsystem* UIManager = LocalPlayer ? LocalPlayer-> GetSubsystem<UNF_UIManagerSubsystem>() : nullptr;

	if (IsValid(UIManager))
	{
		Screen = Cast<UNF_BuildShopScreen>(
			UIManager->PushScreen(
				ScreenClass,
				ENF_ScreenInputMode::GameAndUI, false));
		if (IsValid(Screen) && !Screen->SetShopViewModel(ShopViewModel))
		{
			UE_LOG(LogTemp, Error, TEXT("BuildShop Manual ViewModel injection failed; closing the local screen."));
			CloseScreen();
		}
	}
}

void UNF_BuildUISubSystem::CloseScreen()
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UNF_UIManagerSubsystem* UIManager = LocalPlayer
		? LocalPlayer->GetSubsystem<UNF_UIManagerSubsystem>()
		: nullptr;

	if (IsValid(Screen) && IsValid(UIManager))
	{
		Screen->SetShopViewModel(nullptr);
		UIManager->RemoveWidget(Screen);
	}

	Screen = nullptr;
}

void UNF_BuildUISubSystem::HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
{
	if (World != BoundWorld.Get()) return;
	CloseScreen();
	ShopViewModel->SetBuildSource(nullptr);
	SetObservedBuild(nullptr);
	BoundWorld.Reset();
}

void UNF_BuildUISubSystem::Deinitialize()
{
	FWorldDelegates::OnWorldCleanup.Remove(WorldCleanupHandle);
	WorldCleanupHandle.Reset();
	CloseScreen();
	ShopViewModel->OnBuildSourceChanged.RemoveAll(this);
	SetObservedBuild(nullptr);
	if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
	{
		if (UNF_ViewModelSubsystem* Models = LocalPlayer->GetSubsystem<UNF_ViewModelSubsystem>())
		{
			Models->UnregisterViewModel(ShopViewModel);
		}
	}
	ShopViewModel = nullptr;
	BoundWorld.Reset();

	Super::Deinitialize();
}

bool UNF_BuildShopScreen::SetShopViewModel(UNF_BuildShopViewModel* InViewModel)
{
	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this);
	if (!View) return false;

	ShopViewModel = InViewModel;
	TScriptInterface<INotifyFieldValueChanged> Source;
	Source.SetObject(InViewModel);
	Source.SetInterface(Cast<INotifyFieldValueChanged>(InViewModel));
	if (!View->SetViewModel(ViewModelSlotName, Source))
	{
		ShopViewModel = nullptr;
		UE_LOG(LogTemp, Error, TEXT("BuildShop WBP %s requires a Manual ViewModel slot named %s."),
			*GetName(), *ViewModelSlotName.ToString());
		return false;
	}
	return true;
}

FReply UNF_BuildShopScreen::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape && IsValid(ShopViewModel.Get()))
	{
		ShopViewModel->RequestClose();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
