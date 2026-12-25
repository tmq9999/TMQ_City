using UnrealBuildTool;
public class TMQCityEditorTarget : TargetRules
{
    public TMQCityEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("TMQCity");
    }
}
