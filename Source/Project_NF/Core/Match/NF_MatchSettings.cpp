#include "Core/Match/NF_MatchSettings.h"

#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "Project_NF.h"

UNF_MatchSettings::UNF_MatchSettings()
{
	MatchMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/ProjectNF/Dev/Level/ReleaseLevel/Release_0_1_0_Level.Release_0_1_0_Level")));
}

FString UNF_MatchSettings::ResolveMatchMapPackageName()
{
	const FString DefaultPackage = DefaultMatchMapPackage;
	const UNF_MatchSettings* Settings = GetDefault<UNF_MatchSettings>();
	if (!Settings || Settings->MatchMap.IsNull())
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[MatchSettings] MatchMap is empty. Falling back to %s."), *DefaultPackage);
		return DefaultPackage;
	}

	const FString PackageName = Settings->MatchMap.ToSoftObjectPath().GetLongPackageName();
	if (PackageName.IsEmpty() || !FPackageName::DoesPackageExist(PackageName))
	{
		UE_LOG(LogProject_NF, Warning,
			TEXT("[MatchSettings] MatchMap '%s' does not exist (missing asset or not cooked into this build). Falling back to %s."),
			*Settings->MatchMap.ToString(), *DefaultPackage);
		return DefaultPackage;
	}
	return PackageName;
}
