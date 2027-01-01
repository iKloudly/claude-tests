using UnrealBuildTool;

public class NineLives3 : ModuleRules
{
	public NineLives3(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore", "UMG", "Json", "PhysicsCore", "RenderCore", "RHI", "ImageCore", "AnimationCore", "AudioMixer" });
	}
}
