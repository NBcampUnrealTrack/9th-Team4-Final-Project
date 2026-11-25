#include "Core/Component/NF_MatchLoadingComponent.h"

#include "Core/Loading/NF_AssetLoadingSettings.h"
#include "Core/Loading/NF_AssetLoadingSubsystem.h"
#include "Core/Loading/NF_ClientLoadReportComponent.h"
#include "Core/Loading/NF_LoadingTypes.h"
#include "Core/NF_GameState.h"
#include "Data/Struct/NF_MatchState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/State/NF_PlayerState.h"

UNF_MatchLoadingComponent::UNF_MatchLoadingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UNF_MatchLoadingComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!HasServerAuthority())
	{
		return;
	}

	if (UGameInstance* GameInstance = GetWorld()->GetGameInstance())
	{
		if (UNF_AssetLoadingSubsystem* Loading = GameInstance->GetSubsystem<UNF_AssetLoadingSubsystem>())
		{
			// 플레이어가 접속하기 전, Waiting 동안 서버 쪽 에셋을 받아 둔다.
			Loading->RequestScope(NF_LoadingScope::Match);
		}
	}

	if (ANF_GameState* GameState = GetWorld()->GetGameState<ANF_GameState>())
	{
		BoundGameState = GameState;
		MatchStateChangedHandle = GameState->OnMatchStateChanged.AddUObject(this, &ThisClass::HandleMatchStateChanged);
	}
}

void UNF_MatchLoadingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ANF_GameState* GameState = BoundGameState.Get())
	{
		GameState->OnMatchStateChanged.Remove(MatchStateChangedHandle);
	}
	BoundGameState.Reset();

	Super::EndPlay(EndPlayReason);
}

bool UNF_MatchLoadingComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return IsValid(Owner) && Owner->HasAuthority() && GetWorld();
}

void UNF_MatchLoadingComponent::RegisterPlayer(APlayerController* PlayerController)
{
	if (!HasServerAuthority() || !IsValid(PlayerController))
	{
		return;
	}

	if (PlayerController->FindComponentByClass<UNF_ClientLoadReportComponent>())
	{
		return;
	}

	// 복제되는 컴포넌트를 서버에서 동적으로 붙이면 소유 클라이언트에도 생성된다.
	UNF_ClientLoadReportComponent* ReportComponent = NewObject<UNF_ClientLoadReportComponent>(
		PlayerController, TEXT("NF_ClientLoadReport"));
	ReportComponent->SetIsReplicated(true);
	PlayerController->AddInstanceComponent(ReportComponent);
	ReportComponent->RegisterComponent();
}

bool UNF_MatchLoadingComponent::IsPlayerLoadComplete(const ANF_PlayerState* PlayerState) const
{
	const UNF_AssetLoadingSettings* Settings = GetDefault<UNF_AssetLoadingSettings>();
	if (!Settings || !Settings->bRequireClientLoadComplete)
	{
		return true;
	}

	if (!IsValid(PlayerState))
	{
		return false;
	}

	const APlayerController* PlayerController = PlayerState->GetPlayerController();
	const UNF_ClientLoadReportComponent* ReportComponent =
		IsValid(PlayerController) ? PlayerController->FindComponentByClass<UNF_ClientLoadReportComponent>() : nullptr;

	return IsValid(ReportComponent) && ReportComponent->IsLoadComplete();
}

bool UNF_MatchLoadingComponent::AreAllPlayersLoadComplete() const
{
	const ANF_GameState* GameState = GetWorld() ? GetWorld()->GetGameState<ANF_GameState>() : nullptr;
	if (!GameState)
	{
		return false;
	}

	bool bAllLoaded = true;
	for (const APlayerState* PlayerState : GameState->PlayerArray)
	{
		const ANF_PlayerState* NFPlayerState = Cast<ANF_PlayerState>(PlayerState);
		if (NFPlayerState && !IsPlayerLoadComplete(NFPlayerState))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Loading] Client has not reported load complete. PlayerId=%d Name=%s"),
				NFPlayerState->GetPlayerId(), *NFPlayerState->GetPlayerName());
			bAllLoaded = false;
		}
	}
	return bAllLoaded;
}

void UNF_MatchLoadingComponent::HandleMatchStateChanged(FNF_MatchState& NewState)
{
	if (NewState.Phase != ENF_MatchPhase::Farming && NewState.Phase != ENF_MatchPhase::Boss)
	{
		return;
	}

	if (UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
	{
		if (UNF_AssetLoadingSubsystem* Loading = GameInstance->GetSubsystem<UNF_AssetLoadingSubsystem>())
		{
			// Farming 동안 보스 에셋을 백그라운드로 받는다. Boss 진입 시점엔 이미 메모리에 있다.
			Loading->RequestScope(NF_LoadingScope::Boss);
		}
	}
}
