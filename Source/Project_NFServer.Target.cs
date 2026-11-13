using UnrealBuildTool;

public class Project_NFServerTarget : TargetRules
{
    public Project_NFServerTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Server;
        DefaultBuildSettings = BuildSettingsVersion.V6;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_7;
        ExtraModuleNames.Add("Project_NF");
    }
}
