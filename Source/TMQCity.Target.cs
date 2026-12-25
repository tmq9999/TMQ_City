using UnrealBuildTool;
public class TMQCityTarget : TargetRules
{
    public TMQCityTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("TMQCity");
    }
}
