// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

namespace UWTags
{
	// === Taxonomy: Category.Natural.Vegetation ===
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Natural_Vegetation_Tree;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Natural_Vegetation_Bush;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Natural_Vegetation_Flower;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Natural_Vegetation_Grass;

	// === Taxonomy: Category.Natural.Rock ===
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Natural_Rock_Boulder;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Natural_Rock_Cliff;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Natural_Rock_Pebble;

	// === Taxonomy: Category.Natural.Water ===
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Natural_Water_Pond;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Natural_Water_River;

	// === Taxonomy: Category.Natural.Terrain ===
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Natural_Terrain_Ground;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Natural_Terrain_Hill;

	// === Taxonomy: Category.Structure ===
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Structure_Wall;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Structure_Floor;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Structure_Ceiling;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Structure_Pillar;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Structure_Stairs;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Structure_Door;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Structure_Window;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Structure_Fence;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Structure_Bridge;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Structure_Arch;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Structure_Roof;

	// === Taxonomy: Category.Furniture ===
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Furniture_Chair;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Furniture_Table;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Furniture_Bed;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Furniture_Shelf;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Furniture_Cabinet;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Furniture_Chest;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Furniture_Bench;

	// === Taxonomy: Category.Prop ===
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Prop_Container;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Prop_Barrel;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Prop_Crate;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Prop_Pot;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Prop_Weapon;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Prop_Tool;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Prop_Food;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Prop_Book;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Prop_Candle;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Prop_Lantern;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Prop_Sign;

	// === Taxonomy: Category.Mechanical ===
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Mechanical_Lever;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Mechanical_Button;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Mechanical_Wheel;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Mechanical_Gear;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Mechanical_Pipe;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Mechanical_Valve;

	// === Taxonomy: Category.Lighting ===
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Lighting_Lamp;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Lighting_Torch;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Lighting_Chandelier;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Lighting_Fireplace;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Lighting_Campfire;

	// === Taxonomy: Category.Vehicle ===
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Vehicle_Cart;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Vehicle_Boat;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Category_Vehicle_Wagon;

	// === Taxonomy: Material ===
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Material_Wood;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Material_Stone;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Material_Metal;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Material_Glass;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Material_Fabric;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Material_Crystal;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Material_Bone;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Material_Ice;

	// === Taxonomy: Function ===
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Destructible;
	// Destruction response patterns — children of Destructible, so HasTag(Destructible)
	// still matches. Each maps to a destruction tech family (see GENRE/destruction docs).
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Destructible_Shatter;    // glass/crystal/ice → instant shards
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Destructible_Splinter;   // wood → planks
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Destructible_Crumble;    // stone/concrete → rubble + dust
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Destructible_Dent;       // metal → deforms (state swap)
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Destructible_Collapse;   // structures → anchor/structural
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Destructible_Carve;      // terrain/voxel → arbitrary deform
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Destructible_StateSwap;  // networked default: intact→damaged→destroyed
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Interactable;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Container;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Climbable;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Sittable;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_LightSource;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Physics;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Hazard;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Pickup;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Blocking;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Decoration;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Switch;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Door;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Function_Platform;

	// === Taxonomy: Destruction (Property axis — what an object HAS) ===
	// Integrity = durability bracket (how much damage before it breaks).
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Destruction_Integrity_Fragile;        // breaks on touch (glass, pottery)
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Destruction_Integrity_Light;          // hand weapons (wood crate)
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Destruction_Integrity_Standard;       // sustained fire (brick wall)
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Destruction_Integrity_Reinforced;     // heavy/explosive only (metal, stone)
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Destruction_Integrity_Indestructible; // never breaks (bedrock, world bounds)
	// Net tier = replication significance. Default Cosmetic (client-only, diverges, no netcode).
	// Authoritative is an explicit opt-in for the few gameplay-affecting cases.
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Destruction_Net_Cosmetic;      // client-side debris, not replicated
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Destruction_Net_Authoritative; // server-replicated destruction state

	// === Taxonomy: Size ===
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Size_Tiny;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Size_Small;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Size_Medium;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Size_Large;
	extern UWTAXONOMY_API FNativeGameplayTag Taxonomy_Size_Huge;
}
