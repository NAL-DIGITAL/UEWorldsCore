// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWInteractionTags — Tags for player-world and object-object interaction types.
 * Used by interactive primitives, affordance checks, and UI prompts.
 */
namespace UWTags
{
	// ========== Interaction Types ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Use;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Grab;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Push;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Pull;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Open;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Close;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Pickup;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Drop;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Sit;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_StandUp;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Enter;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Exit;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Drive;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Hide;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Harvest;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Build;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Craft;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Cook;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Repair;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Unlock;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Lock;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Read;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Talk;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Trade;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Photograph;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Dance;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Swing;
	extern UEWORLDSCORE_API FNativeGameplayTag Interaction_Climb;

	// ========== Object Affordances (what can be done with it) ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Openable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Lockable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Breakable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Movable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Sittable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Climbable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Swingable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Harvestable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Cookable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Fuellable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Rideable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Readable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Activatable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Rotatable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Stackable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Grabbable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Throwable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Kickable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Flippable;
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Hideable;

	// Simulation affordances (used by village/emergent scenario builder)
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Eat;   // food station
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Rest;  // bed / sleeping spot
	extern UEWORLDSCORE_API FNativeGameplayTag Affordance_Work;  // workbench / job site

	// ========== Puzzle Tags ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Puzzle_SequenceLock;
	extern UEWORLDSCORE_API FNativeGameplayTag Puzzle_PressurePlate;
	extern UEWORLDSCORE_API FNativeGameplayTag Puzzle_LaserGrid;
	extern UEWORLDSCORE_API FNativeGameplayTag Puzzle_MirrorReflection;
	extern UEWORLDSCORE_API FNativeGameplayTag Puzzle_BlockPush;
	extern UEWORLDSCORE_API FNativeGameplayTag Puzzle_Logic;
	extern UEWORLDSCORE_API FNativeGameplayTag Puzzle_Pattern;
	extern UEWORLDSCORE_API FNativeGameplayTag Puzzle_Timing;

	// ========== Resource Tags ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Resource_Wood;
	extern UEWORLDSCORE_API FNativeGameplayTag Resource_Stone;
	extern UEWORLDSCORE_API FNativeGameplayTag Resource_Ore;
	extern UEWORLDSCORE_API FNativeGameplayTag Resource_Plant;
	extern UEWORLDSCORE_API FNativeGameplayTag Resource_Fiber;
	extern UEWORLDSCORE_API FNativeGameplayTag Resource_Water;
	extern UEWORLDSCORE_API FNativeGameplayTag Resource_Food;
	extern UEWORLDSCORE_API FNativeGameplayTag Resource_Fuel;

	// ========== Tool Tags ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Tool_Axe;
	extern UEWORLDSCORE_API FNativeGameplayTag Tool_Pickaxe;
	extern UEWORLDSCORE_API FNativeGameplayTag Tool_Shovel;
	extern UEWORLDSCORE_API FNativeGameplayTag Tool_Hammer;
	extern UEWORLDSCORE_API FNativeGameplayTag Tool_Knife;
	extern UEWORLDSCORE_API FNativeGameplayTag Tool_FishingRod;
	extern UEWORLDSCORE_API FNativeGameplayTag Tool_Torch;
	extern UEWORLDSCORE_API FNativeGameplayTag Tool_Wrench;
}
