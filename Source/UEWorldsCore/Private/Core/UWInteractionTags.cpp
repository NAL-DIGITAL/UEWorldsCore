// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWInteractionTags.h"

namespace UWTags
{
	// Interaction Types
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Use, "UW.Interaction.Use");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Grab, "UW.Interaction.Grab");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Push, "UW.Interaction.Push");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Pull, "UW.Interaction.Pull");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Open, "UW.Interaction.Open");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Close, "UW.Interaction.Close");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Pickup, "UW.Interaction.Pickup");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Drop, "UW.Interaction.Drop");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Sit, "UW.Interaction.Sit");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_StandUp, "UW.Interaction.StandUp");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Enter, "UW.Interaction.Enter");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Exit, "UW.Interaction.Exit");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Drive, "UW.Interaction.Drive");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Hide, "UW.Interaction.Hide");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Harvest, "UW.Interaction.Harvest");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Build, "UW.Interaction.Build");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Craft, "UW.Interaction.Craft");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Cook, "UW.Interaction.Cook");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Repair, "UW.Interaction.Repair");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Unlock, "UW.Interaction.Unlock");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Lock, "UW.Interaction.Lock");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Read, "UW.Interaction.Read");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Talk, "UW.Interaction.Talk");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Trade, "UW.Interaction.Trade");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Photograph, "UW.Interaction.Photograph");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Dance, "UW.Interaction.Dance");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Swing, "UW.Interaction.Swing");
	UE_DEFINE_GAMEPLAY_TAG(Interaction_Climb, "UW.Interaction.Climb");

	// Object Affordances
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Openable, "UW.Affordance.Openable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Lockable, "UW.Affordance.Lockable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Breakable, "UW.Affordance.Breakable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Movable, "UW.Affordance.Movable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Sittable, "UW.Affordance.Sittable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Climbable, "UW.Affordance.Climbable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Swingable, "UW.Affordance.Swingable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Harvestable, "UW.Affordance.Harvestable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Cookable, "UW.Affordance.Cookable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Fuellable, "UW.Affordance.Fuellable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Rideable, "UW.Affordance.Rideable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Readable, "UW.Affordance.Readable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Activatable, "UW.Affordance.Activatable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Rotatable, "UW.Affordance.Rotatable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Stackable, "UW.Affordance.Stackable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Grabbable, "UW.Affordance.Grabbable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Throwable, "UW.Affordance.Throwable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Kickable, "UW.Affordance.Kickable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Flippable, "UW.Affordance.Flippable");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Hideable, "UW.Affordance.Hideable");

	// Simulation affordances
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Eat,  "UW.Affordance.Eat");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Rest, "UW.Affordance.Rest");
	UE_DEFINE_GAMEPLAY_TAG(Affordance_Work, "UW.Affordance.Work");

	// Puzzle Tags
	UE_DEFINE_GAMEPLAY_TAG(Puzzle_SequenceLock, "UW.Puzzle.SequenceLock");
	UE_DEFINE_GAMEPLAY_TAG(Puzzle_PressurePlate, "UW.Puzzle.PressurePlate");
	UE_DEFINE_GAMEPLAY_TAG(Puzzle_LaserGrid, "UW.Puzzle.LaserGrid");
	UE_DEFINE_GAMEPLAY_TAG(Puzzle_MirrorReflection, "UW.Puzzle.MirrorReflection");
	UE_DEFINE_GAMEPLAY_TAG(Puzzle_BlockPush, "UW.Puzzle.BlockPush");
	UE_DEFINE_GAMEPLAY_TAG(Puzzle_Logic, "UW.Puzzle.Logic");
	UE_DEFINE_GAMEPLAY_TAG(Puzzle_Pattern, "UW.Puzzle.Pattern");
	UE_DEFINE_GAMEPLAY_TAG(Puzzle_Timing, "UW.Puzzle.Timing");

	// Resource Tags
	UE_DEFINE_GAMEPLAY_TAG(Resource_Wood, "UW.Resource.Wood");
	UE_DEFINE_GAMEPLAY_TAG(Resource_Stone, "UW.Resource.Stone");
	UE_DEFINE_GAMEPLAY_TAG(Resource_Ore, "UW.Resource.Ore");
	UE_DEFINE_GAMEPLAY_TAG(Resource_Plant, "UW.Resource.Plant");
	UE_DEFINE_GAMEPLAY_TAG(Resource_Fiber, "UW.Resource.Fiber");
	UE_DEFINE_GAMEPLAY_TAG(Resource_Water, "UW.Resource.Water");
	UE_DEFINE_GAMEPLAY_TAG(Resource_Food, "UW.Resource.Food");
	UE_DEFINE_GAMEPLAY_TAG(Resource_Fuel, "UW.Resource.Fuel");

	// Tool Tags
	UE_DEFINE_GAMEPLAY_TAG(Tool_Axe, "UW.Tool.Axe");
	UE_DEFINE_GAMEPLAY_TAG(Tool_Pickaxe, "UW.Tool.Pickaxe");
	UE_DEFINE_GAMEPLAY_TAG(Tool_Shovel, "UW.Tool.Shovel");
	UE_DEFINE_GAMEPLAY_TAG(Tool_Hammer, "UW.Tool.Hammer");
	UE_DEFINE_GAMEPLAY_TAG(Tool_Knife, "UW.Tool.Knife");
	UE_DEFINE_GAMEPLAY_TAG(Tool_FishingRod, "UW.Tool.FishingRod");
	UE_DEFINE_GAMEPLAY_TAG(Tool_Torch, "UW.Tool.Torch");
	UE_DEFINE_GAMEPLAY_TAG(Tool_Wrench, "UW.Tool.Wrench");
}
