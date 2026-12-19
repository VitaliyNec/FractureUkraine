using UnrealBuildTool;

public class FractureUkraineTarget : TargetRules
{
    public FractureUkraineTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("FractureUkraine");
    }
}
