// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWEnvironmentTags — Tags for weather, biomes, time of day, and world state.
 * Used by UWWeatherSubsystem, UWCalendarSubsystem, UWDayNightCycle, survival systems.
 */
namespace UWTags
{
	// ========== Weather Types ==========
	extern UWENVIRONMENT_API FNativeGameplayTag Weather_Clear;
	extern UWENVIRONMENT_API FNativeGameplayTag Weather_Cloudy;
	extern UWENVIRONMENT_API FNativeGameplayTag Weather_Rain;
	extern UWENVIRONMENT_API FNativeGameplayTag Weather_HeavyRain;
	extern UWENVIRONMENT_API FNativeGameplayTag Weather_Storm;
	extern UWENVIRONMENT_API FNativeGameplayTag Weather_Thunder;
	extern UWENVIRONMENT_API FNativeGameplayTag Weather_Snow;
	extern UWENVIRONMENT_API FNativeGameplayTag Weather_Blizzard;
	extern UWENVIRONMENT_API FNativeGameplayTag Weather_Fog;
	extern UWENVIRONMENT_API FNativeGameplayTag Weather_HeavyFog;
	extern UWENVIRONMENT_API FNativeGameplayTag Weather_Sandstorm;
	extern UWENVIRONMENT_API FNativeGameplayTag Weather_Hail;
	extern UWENVIRONMENT_API FNativeGameplayTag Weather_Wind;

	// ========== Biome Types ==========
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Forest;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Desert;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Tundra;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Swamp;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Mountain;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Ocean;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Cave;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Volcanic;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Grassland;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Urban;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Dungeon;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Ruins;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Jungle;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Arctic;
	extern UWENVIRONMENT_API FNativeGameplayTag Biome_Beach;

	// ========== Season ==========
	extern UWENVIRONMENT_API FNativeGameplayTag Season_Spring;
	extern UWENVIRONMENT_API FNativeGameplayTag Season_Summer;
	extern UWENVIRONMENT_API FNativeGameplayTag Season_Autumn;
	extern UWENVIRONMENT_API FNativeGameplayTag Season_Winter;

	// ========== Time of Day ==========
	extern UWENVIRONMENT_API FNativeGameplayTag TimeOfDay_Dawn;
	extern UWENVIRONMENT_API FNativeGameplayTag TimeOfDay_Morning;
	extern UWENVIRONMENT_API FNativeGameplayTag TimeOfDay_Noon;
	extern UWENVIRONMENT_API FNativeGameplayTag TimeOfDay_Afternoon;
	extern UWENVIRONMENT_API FNativeGameplayTag TimeOfDay_Dusk;
	extern UWENVIRONMENT_API FNativeGameplayTag TimeOfDay_Evening;
	extern UWENVIRONMENT_API FNativeGameplayTag TimeOfDay_Night;
	extern UWENVIRONMENT_API FNativeGameplayTag TimeOfDay_Midnight;

	// ========== Hazard Types ==========
	extern UWENVIRONMENT_API FNativeGameplayTag Hazard_Fire;
	extern UWENVIRONMENT_API FNativeGameplayTag Hazard_Lava;
	extern UWENVIRONMENT_API FNativeGameplayTag Hazard_Spike;
	extern UWENVIRONMENT_API FNativeGameplayTag Hazard_Crush;
	extern UWENVIRONMENT_API FNativeGameplayTag Hazard_Ice;
	extern UWENVIRONMENT_API FNativeGameplayTag Hazard_Poison;
	extern UWENVIRONMENT_API FNativeGameplayTag Hazard_Acid;
	extern UWENVIRONMENT_API FNativeGameplayTag Hazard_Electric;
	extern UWENVIRONMENT_API FNativeGameplayTag Hazard_Radiation;
	extern UWENVIRONMENT_API FNativeGameplayTag Hazard_Void;
	extern UWENVIRONMENT_API FNativeGameplayTag Hazard_Drowning;
	extern UWENVIRONMENT_API FNativeGameplayTag Hazard_Falling;

	// ========== World State ==========
	extern UWENVIRONMENT_API FNativeGameplayTag World_Safe;
	extern UWENVIRONMENT_API FNativeGameplayTag World_Dangerous;
	extern UWENVIRONMENT_API FNativeGameplayTag World_Dark;
	extern UWENVIRONMENT_API FNativeGameplayTag World_Lit;
	extern UWENVIRONMENT_API FNativeGameplayTag World_Underwater;
	extern UWENVIRONMENT_API FNativeGameplayTag World_Indoor;
	extern UWENVIRONMENT_API FNativeGameplayTag World_Outdoor;

	// ========== Temperature Zones ==========
	extern UWENVIRONMENT_API FNativeGameplayTag Temperature_Freezing;
	extern UWENVIRONMENT_API FNativeGameplayTag Temperature_Cold;
	extern UWENVIRONMENT_API FNativeGameplayTag Temperature_Comfortable;
	extern UWENVIRONMENT_API FNativeGameplayTag Temperature_Warm;
	extern UWENVIRONMENT_API FNativeGameplayTag Temperature_Hot;
	extern UWENVIRONMENT_API FNativeGameplayTag Temperature_Scorching;
}
