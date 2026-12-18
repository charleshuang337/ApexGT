using UnrealBuildTool;

public class ApexGTEditorTarget : TargetRules
{
    public ApexGTEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("ApexGT");
    }
}
