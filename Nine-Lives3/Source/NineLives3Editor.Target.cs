using UnrealBuildTool;

public class NineLives3EditorTarget : TargetRules
{
	public NineLives3EditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("NineLives3");
	}
}
