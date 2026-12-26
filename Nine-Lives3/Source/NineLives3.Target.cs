using UnrealBuildTool;

public class NineLives3Target : TargetRules
{
	public NineLives3Target(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("NineLives3");
	}
}
