// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Project_NF : ModuleRules
{
	public Project_NF(ReadOnlyTargetRules Target) : base(Target)
	{
		//PublicDependencyModuleNames.AddRange(new string[] { "EnhancedInput", "AnimGraphRuntime", "Chooser", "PoseSearch", "MotionWarping", "AnimationWarpingRuntime" });
		PublicIncludePaths.Add(System.IO.Path.Combine(ModuleDirectory, "Player/MotionMatching"));

		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"PhysicsCore", // Physical Material 사용
			"DeveloperSettings", // GE Manager Setting의 UDeveloperSettings 사용
			"NetCore", // GAS TargetData의 FVector_NetQuantize 직렬화에 필요.
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem", //@경환   몬스터	NavMesh를 위해 추가함
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"ModelViewViewModel",
			"FieldNotification",
			"ContextualAnimation",
			"Chooser",
			"PoseSearch",
			"MotionWarping",
			"AnimGraphRuntime",
			"AnimGraphRuntime",
			"AnimationWarpingRuntime"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {"CoreOnline", "OnlineSubsystem", "OnlineSubsystemUtils", "EngineCameras" });
		PrivateDependencyModuleNames.Add("Niagara");
		PrivateDependencyModuleNames.Add("EngineSettings"); // UGameMapsSettings: dedicated server Match Map
		PrivateDependencyModuleNames.AddRange(new string[] { "HTTP", "Json" }); // 외부 서버 명부(NF_ServerDirectory)
		PrivateDependencyModuleNames.AddRange(new string[] {"CoreOnline", "OnlineSubsystem", "OnlineSubsystemUtils", "EngineCameras", "Niagara" });
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "StateTreeEditorModule", "PropertyBindingUtils", "UnrealEd", "AssetRegistry",
				"AnimationModifierLibrary", "UMGEditor", "BlueprintGraph" }); // editor-only (depends on UnrealEd); must stay out of Server/Game targets
		}
		AddEngineThirdPartyPrivateStaticDependencies(Target, "Steamworks");
		
		DynamicallyLoadedModuleNames.Add("OnlineSubsystemSteam");
		// FOnlineSubsystemSteam::TriggerOnSteamServerLoginCompletedDelegates(헤더 인라인)만 쓰므로 링크 없이 헤더 경로만 추가한다.
		PrivateIncludePathModuleNames.Add("OnlineSubsystemSteam");

		PublicIncludePaths.AddRange(new string[] {
			"Project_NF"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
