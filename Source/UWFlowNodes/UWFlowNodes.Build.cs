// Copyright NALWorlds Team. All Rights Reserved.

using UnrealBuildTool;

public class UWFlowNodes : ModuleRules
{
	public UWFlowNodes(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"Flow",           // FlowGraph plugin
			"UEWorldsCore",    // Core primitives, subsystem
			"UWCharacter",     // UWCharacter (FlowNode_Character)
			"UWGameplay"       // MatchFlowSubsystem (FlowNode_EndMatch)
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"GameplayAbilities",     // ApplyEffect node
			"UWCommonUI",            // Notification node (HUD subsystem)
			"UWInventory",           // Inventory FlowNodes
			"UWProgression",         // Quest FlowNodes
			"UWSocial",              // Dialogue FlowNodes (UWDialogueComponent/Subsystem)
			"ProceduralDungeon",     // Dungeon generation FlowNode
			"UWAnimation",           // Animation FlowNodes (SetAnimStyle, PlayInteraction)
			"Inkpot",                // Ink narrative runtime (InkStory FlowNode)
			"InkPlusPlus",           // Ink runtime core
			"PCG"                    // PCG runtime (ExecutePCG FlowNode)
		});
	}
}
