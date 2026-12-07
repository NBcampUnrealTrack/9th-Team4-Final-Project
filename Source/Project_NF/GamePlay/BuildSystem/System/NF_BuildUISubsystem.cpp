#include "NF_BuildUISubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Subsystems/SubsystemCollection.h"
#include "UI/System/NF_ViewModelSubsystem.h"
#include "UI/ViewModel/BuildShop/NF_BuildShopViewModel.h"
#include "Player/Character/Component/NF_BuildComponent.h"
#include "UI/System/NF_UIManagerSubsystem.h"
#include "INotifyFieldValueChanged.h"
#include "UI/Widget/BuildShop/NF_BuildShopScreenWidget.h"

void UNF_BuildUISubSystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UNF_UIManagerSubsystem>();
	Collection.InitializeDependency<UNF_ViewModelSubsystem>();
	ShopViewModel = NewObject<UNF_BuildShopViewModel>(this);
	ShopViewModel->OnBuildSourceChanged.AddUObject(this, &ThisClass::HandleBuildSourceChanged);
	const auto OpenField = ShopViewModel->GetFieldNotificationDescriptor().GetField(
		ShopViewModel->GetClass(), TEXT("bIsShopOpen"));
	if (ensure(OpenField.IsValid()))
	{
		ShopViewModel->AddFieldValueChangedDelegate(OpenField,
			INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateWeakLambda(this,
				[this](UObject*, UE::FieldNotification::FFieldId) { RefreshScreen(); }));
	}
	GetLocalPlayer()->GetSubsystem<UNF_ViewModelSubsystem>()->RegisterViewModel(ShopViewModel);
	WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddUObject(this, &ThisClass::HandleWorldCleanup);
}

void UNF_BuildUISubSystem::ConfigureScreen(TSubclassOf<UNF_BuildShopScreenWidget> InScreenClass)
{
	if (ScreenClass != InScreenClass)
	{
		CloseScreen();
		ScreenClass = InScreenClass;
	}

	RefreshScreen();
}

void UNF_BuildUISubSystem::HandleBuildSourceChanged(UNF_BuildComponent* NewBuild)
{
	UWorld* NewWorld = NewBuild ? NewBuild->GetWorld() : nullptr;
	if (BoundWorld.Get() != NewWorld)
	{
		CloseScreen();
	}
	BoundWorld = NewWorld;
	RefreshScreen();
}

void UNF_BuildUISubSystem::RefreshScreen()
{
	if (!BoundWorld.IsValid() || !IsValid(ShopViewModel) || !ShopViewModel->IsShopOpen())
	{
		CloseScreen();
		return;
	}

	if (!ScreenClass)
	{
		return;
	}

	if (IsValid(Screen) && Screen->GetParent() != nullptr)
	{
		return;
	}

	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UNF_UIManagerSubsystem* UIManager = LocalPlayer ? LocalPlayer->GetSubsystem<UNF_UIManagerSubsystem>() : nullptr;

	if (IsValid(UIManager))
	{
		Screen = Cast<UNF_BuildShopScreenWidget>(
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
	BoundWorld.Reset();
}

void UNF_BuildUISubSystem::Deinitialize()
{
	FWorldDelegates::OnWorldCleanup.Remove(WorldCleanupHandle);
	WorldCleanupHandle.Reset();
	CloseScreen();
	ShopViewModel->OnBuildSourceChanged.RemoveAll(this);
	ShopViewModel->RemoveAllFieldValueChangedDelegates(this);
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
