using UnrealBuildTool;

public class CloudToolsEditor : ModuleRules
{
    public CloudToolsEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "AssetRegistry", "MaterialEditor", "CloudTools", "StylizedCloudRuntime",
            "MeshDescription", "StaticMeshDescription" });
    }
}
