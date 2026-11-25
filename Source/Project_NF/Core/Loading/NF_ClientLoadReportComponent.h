#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NF_ClientLoadReportComponent.generated.h"

class ANF_GameState;
struct FNF_MatchState;

/**
 * 매치 맵에서 PlayerController에 붙는 컴포넌트.
 * 서버의 UNF_MatchLoadingComponent::RegisterPlayer가 동적으로 부착하므로
 * PlayerController 클래스/BP를 수정할 필요가 없다.
 *
 * 로컬 클라이언트:
 *  - Match 범위 로딩이 끝나면 서버에 완료를 1회 보고한다.
 *  - 페이즈가 Waiting을 벗어나면 로딩 화면을 닫고, Farming에서 Boss 범위를 미리 받는다.
 * 서버:
 *  - 보고 수신 여부(bLoadComplete)를 보관한다.
 */
UCLASS(ClassGroup = (NF))
class PROJECT_NF_API UNF_ClientLoadReportComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_ClientLoadReportComponent();

	/** 서버 전용: 이 클라이언트가 Match 범위 로딩 완료를 보고했는가 */
	bool IsLoadComplete() const { return bLoadComplete; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION(Server, Reliable)
	void ServerReportLoadComplete();

	bool IsOwnedByLocalController() const;
	void HandleLocalMatchScopeLoaded();
	void TryBindGameState();
	void HandleMatchStateChanged(FNF_MatchState& NewState);

	bool bLoadComplete = false;
	bool bReportSent = false;

	TWeakObjectPtr<ANF_GameState> BoundGameState;
	FDelegateHandle MatchStateChangedHandle;
	FTimerHandle BindGameStateTimerHandle;
};
