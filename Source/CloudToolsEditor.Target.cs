using UnrealBuildTool;

public class CloudToolsEditorTarget : TargetRules
{
    public CloudToolsEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("CloudTools");
        ExtraModuleNames.Add("CloudToolsEditor");
    }
}
