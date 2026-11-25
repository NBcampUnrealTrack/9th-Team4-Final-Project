#include "Core/Loading/NF_AssetLoadingSubsystem.h"

#include "Core/Loading/NF_AssetLoadingSettings.h"
#include "Core/Loading/NF_LoadingTypes.h"
#include "Core/Loading/NF_PreloadManifest.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogNFLoading, Log, All);

void UNF_AssetLoadingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	RequestScope(NF_LoadingScope::Global);
}

void UNF_AssetLoadingSubsystem::Deinitialize()
{
	TArray<FName> ScopeNames;
	Scopes.GetKeys(ScopeNames);
	for (const FName& ScopeName : ScopeNames)
	{
		ReleaseScope(ScopeName);
	}

	Super::Deinitialize();
}

void UNF_AssetLoadingSubsystem::RequestScope(FName ScopeName, FSimpleDelegate OnComplete)
{
	if (FScopeEntry* Existing = Scopes.Find(ScopeName))
	{
		if (Existing->bLoaded)
		{
			OnComplete.ExecuteIfBound();
		}
		else if (OnComplete.IsBound())
		{
			Existing->PendingCallbacks.Add(MoveTemp(OnComplete));
		}
		return;
	}

	FScopeEntry& Entry = Scopes.Add(ScopeName);
	if (OnComplete.IsBound())
	{
		Entry.PendingCallbacks.Add(MoveTemp(OnComplete));
	}

	// 매니페스트는 Soft 참조만 담은 작은 DataAsset이므로 동기 로드한다. 실제 내용물만 비동기로 받는다.
	const UNF_AssetLoadingSettings* Settings = GetDefault<UNF_AssetLoadingSettings>();
	const UNF_PreloadManifest* Manifest = Settings ? Settings->GetManifestForScope(ScopeName).LoadSynchronous() : nullptr;

	TArray<FSoftObjectPath> Paths;
	if (Manifest)
	{
		Manifest->GatherPaths(Paths);
	}

	if (Paths.IsEmpty())
	{
		UE_LOG(LogNFLoading, Log, TEXT("[Loading] Scope '%s' has no manifest assets; completing immediately."), *ScopeName.ToString());
		CompleteScope(ScopeName);
		return;
	}

	UE_LOG(LogNFLoading, Log, TEXT("[Loading] Scope '%s' async load started. AssetCount=%d"), *ScopeName.ToString(), Paths.Num());

	// 이미 메모리에 있는 에셋뿐이면 콜백이 RequestAsyncLoad 내부에서 바로 호출될 수 있다.
	// 엔트리를 먼저 만들어 두었으므로 그 경우에도 안전하다.
	TSharedPtr<FStreamableHandle> Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
		Paths,
		FStreamableDelegate::CreateUObject(this, &ThisClass::HandleScopeLoaded, ScopeName),
		FStreamableManager::AsyncLoadHighPriority);

	FScopeEntry* EntryAfterRequest = Scopes.Find(ScopeName);
	if (!EntryAfterRequest)
	{
		// 콜백 안에서 범위가 해제된 경우
		if (Handle.IsValid())
		{
			Handle->ReleaseHandle();
		}
		return;
	}

	EntryAfterRequest->Handle = Handle;
	if (!Handle.IsValid())
	{
		UE_LOG(LogNFLoading, Warning, TEXT("[Loading] Scope '%s' async load request failed; completing without assets."), *ScopeName.ToString());
		CompleteScope(ScopeName);
	}
}

void UNF_AssetLoadingSubsystem::ReleaseScope(FName ScopeName)
{
	FScopeEntry Entry;
	if (!Scopes.RemoveAndCopyValue(ScopeName, Entry))
	{
		return;
	}

	if (Entry.Handle.IsValid())
	{
		if (Entry.Handle->IsLoadingInProgress())
		{
			Entry.Handle->CancelHandle();
		}
		else
		{
			Entry.Handle->ReleaseHandle();
		}
	}

	UE_LOG(LogNFLoading, Log, TEXT("[Loading] Scope '%s' released. WasLoaded=%d"), *ScopeName.ToString(), Entry.bLoaded ? 1 : 0);
}

bool UNF_AssetLoadingSubsystem::IsScopeRequested(FName ScopeName) const
{
	return Scopes.Contains(ScopeName);
}

bool UNF_AssetLoadingSubsystem::IsScopeLoaded(FName ScopeName) const
{
	const FScopeEntry* Entry = Scopes.Find(ScopeName);
	return Entry && Entry->bLoaded;
}

float UNF_AssetLoadingSubsystem::GetScopeProgress(FName ScopeName) const
{
	const FScopeEntry* Entry = Scopes.Find(ScopeName);
	if (!Entry)
	{
		return 0.0f;
	}
	if (Entry->bLoaded)
	{
		return 1.0f;
	}
	return Entry->Handle.IsValid() ? Entry->Handle->GetProgress() : 0.0f;
}

void UNF_AssetLoadingSubsystem::HandleScopeLoaded(FName ScopeName)
{
	UE_LOG(LogNFLoading, Log, TEXT("[Loading] Scope '%s' async load completed."), *ScopeName.ToString());
	CompleteScope(ScopeName);
}

void UNF_AssetLoadingSubsystem::CompleteScope(FName ScopeName)
{
	FScopeEntry* Entry = Scopes.Find(ScopeName);
	if (!Entry || Entry->bLoaded)
	{
		return;
	}

	Entry->bLoaded = true;

	// 콜백이 다른 범위를 요청/해제하며 맵을 변경할 수 있으므로 꺼내서 실행한다.
	TArray<FSimpleDelegate> Callbacks = MoveTemp(Entry->PendingCallbacks);
	for (FSimpleDelegate& Callback : Callbacks)
	{
		Callback.ExecuteIfBound();
	}
}
