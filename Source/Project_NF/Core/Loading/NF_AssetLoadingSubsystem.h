#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NF_AssetLoadingSubsystem.generated.h"

struct FStreamableHandle;

/**
 * 범위(Scope) 단위 비동기 로딩 실행·보관자.
 *
 * - 게임 규칙(매치 상태, 페이즈)을 모른다. "언제"는 호출하는 쪽이 정한다.
 * - GameInstance 수명이므로 맵 이동 중에도 핸들이 유지되어,
 *   미리 로드한 에셋이 이동 중 GC에 수거되지 않는다.
 * - Release는 핸들을 놓을 뿐이며 실제 메모리 해제는 다음 GC(맵 이동 시 자동)에 일어난다.
 */
UCLASS()
class PROJECT_NF_API UNF_AssetLoadingSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/**
	 * 범위 로드를 요청한다. 이미 요청된 범위면 중복 로드하지 않는다.
	 * OnComplete는 로드가 끝나면(이미 끝났으면 즉시) 호출된다.
	 * 범위가 완료 전에 해제되면 OnComplete는 호출되지 않는다.
	 */
	void RequestScope(FName ScopeName, FSimpleDelegate OnComplete = FSimpleDelegate());

	/** 범위의 핸들을 놓는다. 로딩 중이면 취소한다. */
	void ReleaseScope(FName ScopeName);

	bool IsScopeRequested(FName ScopeName) const;
	bool IsScopeLoaded(FName ScopeName) const;

	/** 0~1. 요청되지 않은 범위는 0. */
	float GetScopeProgress(FName ScopeName) const;

private:
	struct FScopeEntry
	{
		TSharedPtr<FStreamableHandle> Handle;
		TArray<FSimpleDelegate> PendingCallbacks;
		bool bLoaded = false;
	};

	void HandleScopeLoaded(FName ScopeName);
	void CompleteScope(FName ScopeName);

	TMap<FName, FScopeEntry> Scopes;
};
