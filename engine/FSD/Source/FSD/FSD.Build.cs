// Compiles authoring code. Only cooked Blueprint data ships.
using UnrealBuildTool;

public class FSD : ModuleRules
{
    // Use the existing Unreal editor's graph and widget compilers.
    public FSD(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "BlueprintGraph", "KismetCompiler",
            "UMG", "UMGEditor", "SlateCore", "AssetRegistry", "MeshDescription", "StaticMeshDescription"
        });
    }
}
