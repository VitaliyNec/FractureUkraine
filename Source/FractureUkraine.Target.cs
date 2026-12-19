using UnrealBuildTool;

public class FractureUkraineTarget : TargetRules
{
    public FractureUkraineTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        ExtraModuleNames.Add("FractureUkraine");
    }
}
