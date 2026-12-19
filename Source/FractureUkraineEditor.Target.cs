using UnrealBuildTool;

public class FractureUkraineEditorTarget : TargetRules
{
    public FractureUkraineEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("FractureUkraine");
    }
}
