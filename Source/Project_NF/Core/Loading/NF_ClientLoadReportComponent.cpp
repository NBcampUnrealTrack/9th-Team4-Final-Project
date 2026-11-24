#include "Core/Loading/NF_ClientLoadReportComponent.h"

#include "Core/Loading/NF_AssetLoadingSubsystem.h"
#include "Core/Loading/NF_LoadingScreenSubsystem.h"
#include "Core/Loading/NF_LoadingTypes.h"
#include "Core/NF_GameState.h"
#include "Data/Enum/NF_MatchPhase.h"
#include "Data/Struct/NF_MatchState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

UNF_ClientLoadReportComponent::UNF_ClientLoadReportComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UNF_ClientLoadReportComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!IsOwnedByLocalController())
	{
		return;
	}

	UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (!GameInstance)
	{
		return;
	}

	// 로딩 화면은 매치메이킹(ServerConnecting)이 예약한 경우에만 맵 로드 직후 이미 떠 있다.
	// PIE 직접 접속처럼 예약이 없으면 띄우지 않는다. 여기서는 닫는 시점만 책임진다.

	// 로비에서 이미 요청했다면 완료 콜백만 붙고, PIE처럼 로비를 거치지 않았다면 여기서 요청된다.
	if (UNF_AssetLoadingSubsystem* Loading = GameInstance->GetSubsystem<UNF_AssetLoadingSubsystem>())
	{
		Loading->RequestScope(NF_LoadingScope::Match,
			FSimpleDelegate::CreateUObject(this, &ThisClass::HandleLocalMatchScopeLoaded));
	}
	else
	{
		HandleLocalMatchScopeLoaded();
	}

	// GameState는 클라이언트에 늦게 복제될 수 있으므로 준비될 때까지 재시도한다.
	TryBindGameState();
}

void UNF_ClientLoadReportComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BindGameStateTimerHandle);
	}

	if (ANF_GameState* GameState = BoundGameState.Get())
	{
		GameState->OnMatchStateChanged.Remove(MatchStateChangedHandle);
	}
	BoundGameState.Reset();

	Super::EndPlay(EndPlayReason);
}

bool UNF_ClientLoadReportComponent::IsOwnedByLocalController() const
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	return PlayerController && PlayerController->IsLocalController();
}

void UNF_ClientLoadReportComponent::HandleLocalMatchScopeLoaded()
{
	if (bReportSent)
	{
		return;
	}
	bReportSent = true;
	ServerReportLoadComplete();
}

void UNF_ClientLoadReportComponent::ServerReportLoadComplete_Implementation()
{
	bLoadComplete = true;
	UE_LOG(LogTemp, Log, TEXT("[Loading] Client load complete reported. Owner=%s"), *GetNameSafe(GetOwner()));
}

void UNF_ClientLoadReportComponent::TryBindGameState()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	ANF_GameState* GameState = World->GetGameState<ANF_GameState>();
	if (!GameState)
	{
		if (!BindGameStateTimerHandle.IsValid())
		{
			World->GetTimerManager().SetTimer(BindGameStateTimerHandle, this, &ThisClass::TryBindGameState, 0.25f, true);
		}
		return;
	}

	World->GetTimerManager().ClearTimer(BindGameStateTimerHandle);
	BoundGameState = GameState;
	MatchStateChangedHandle = GameState->OnMatchStateChanged.AddUObject(this, &ThisClass::HandleMatchStateChanged);

	FNF_MatchState CurrentState = GameState->GetMatchState();
	HandleMatchStateChanged(CurrentState);
}

void UNF_ClientLoadReportComponent::HandleMatchStateChanged(FNF_MatchState& NewState)
{
	UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (!GameInstance)
	{
		return;
	}

	if (NewState.Phase != ENF_MatchPhase::Waiting)
	{
		// 서버가 Build 이후로 넘어갔다 = 전원 준비 완료. 로딩 화면을 닫는다.
		if (UNF_LoadingScreenSubsystem* LoadingScreen = GameInstance->GetSubsystem<UNF_LoadingScreenSubsystem>())
		{
			LoadingScreen->HideOverlay();
		}
	}

	if (NewState.Phase == ENF_MatchPhase::Farming || NewState.Phase == ENF_MatchPhase::Boss)
	{
		if (UNF_AssetLoadingSubsystem* Loading = GameInstance->GetSubsystem<UNF_AssetLoadingSubsystem>())
		{
			Loading->RequestScope(NF_LoadingScope::Boss);
		}
	}
}
