using UnrealBuildTool;

public class StylizedCloudEditor : ModuleRules
{
    public StylizedCloudEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core" });
        PrivateDependencyModuleNames.AddRange(new[] {
            "CoreUObject", "Engine", "UnrealEd", "StylizedCloudRuntime",
            "Slate", "SlateCore", "InputCore", "ToolMenus", "LevelEditor",
            "RenderCore", "RHI", "ImageWrapper", "ImageCore"
        });
    }
}
