using UnrealBuildTool;

public class FractureUkraineEditorTarget : TargetRules
{
    public FractureUkraineEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        ExtraModuleNames.Add("FractureUkraine");
    }
}
