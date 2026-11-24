#include "Core/Loading/NF_AssetLoadingSettings.h"

#include "Core/Loading/NF_LoadingTypes.h"
#include "Core/Loading/NF_PreloadManifest.h"

TSoftObjectPtr<UNF_PreloadManifest> UNF_AssetLoadingSettings::GetManifestForScope(FName ScopeName) const
{
	if (ScopeName == NF_LoadingScope::Global) return GlobalManifest;
	if (ScopeName == NF_LoadingScope::Match) return MatchManifest;
	if (ScopeName == NF_LoadingScope::Boss) return BossManifest;
	return nullptr;
}
