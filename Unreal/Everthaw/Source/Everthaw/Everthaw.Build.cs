using UnrealBuildTool;

public class Everthaw : ModuleRules
{
	public Everthaw(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Deliberately minimal: no EnhancedInput, UMG, Sockets, or Online
		// modules. Menus are AHUD/Canvas, input is polled key state, and the
		// optional Java server link is an offline stub (see
		// EverthawServerLink.h), so nothing here can break the first compile
		// because of a plugin that is not enabled.
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore"
		});
	}
}
