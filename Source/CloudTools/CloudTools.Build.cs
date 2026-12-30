using UnrealBuildTool;

public class CloudTools : ModuleRules
{
    public CloudTools(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] { "StylizedCloudRuntime", "RHI" });
    }
}
