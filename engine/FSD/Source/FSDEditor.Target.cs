// Registers the editor-only Blueprint authoring project.
using UnrealBuildTool;

public class FSDEditorTarget : TargetRules
{
    // Cook assets against the stock UE 4.27 modules.
    public FSDEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V2;
        ExtraModuleNames.Add("FSD");
    }
}
