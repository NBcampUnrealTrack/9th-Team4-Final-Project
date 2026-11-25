#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NF_MatchLoadingComponent.generated.h"

class APlayerController;
class ANF_GameState;
class ANF_PlayerState;
struct FNF_MatchState;

/**
 * GameMode에 부착하는 서버 전용 컴포넌트. 매치 맵의 로딩을 담당한다.
 *
 * - 서버 쪽 Match 범위를 미리 로드하고, Farming 진입 시 Boss 범위를 미리 로드한다.
 * - 접속한 PlayerController에 UNF_ClientLoadReportComponent를 부착하고,
 *   각 클라이언트의 로딩 완료 보고 여부를 GameMode에 알려준다.
 */
UCLASS()
class PROJECT_NF_API UNF_MatchLoadingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_MatchLoadingComponent();

	/** PostLogin에서 호출. 클라이언트 로딩 보고 컴포넌트를 부착한다. */
	void RegisterPlayer(APlayerController* PlayerController);

	/** 해당 플레이어가 클라이언트 로딩 완료를 보고했는가. 설정에서 대기를 끄면 항상 true. */
	bool IsPlayerLoadComplete(const ANF_PlayerState* PlayerState) const;

	/** 현재 접속한 모든 플레이어가 로딩을 마쳤는가. 진단 로그용. */
	bool AreAllPlayersLoadComplete() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool HasServerAuthority() const;
	void HandleMatchStateChanged(FNF_MatchState& NewState);

	TWeakObjectPtr<ANF_GameState> BoundGameState;
	FDelegateHandle MatchStateChangedHandle;
};
