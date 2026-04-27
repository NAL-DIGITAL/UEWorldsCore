// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "StarterKits/UWGenreStarterKit.h"

// Forward declarations for actual actor classes
// UWObjects module (/Script/UWObjects.*)
class AUWConveyorBelt;
class AUWShopDisplay;
class AUWCounter;
class AUWGameTimer;
class AUWPlatform;
class AUWFallingPlatform;
class AUWBouncePad;
class AUWCheckpoint;
class AUWTeleporter;
class AUWEffectVolume;
class AUWSpawner;
class AUWFarmPlot;
class AUWSprinkler;
class AUWFishingSpot;

// UEWorldsCore module (/Script/UEWorldsCore.*)
class AUWZone;

// UWGameplay module (/Script/UWGameplay.*)
class AUWBuildZone;
class AUWSecurityCamera;
class AUWAlarmTrigger;
class AUWLaserGridTrap;
class AUWHidingSpot;
class AUWJumpscareVolume;
class AUWHideSpot;

// UWAI module (/Script/UWAI.*)
class AUWPetCompanion;

// Game modes (/Script/UWGameplay.*)
class AUWCreatorGameMode;
class AUWRaceGameMode;
class AUWHorrorGameMode;

/**
 * UWDefaultStarterKits - Static factory that creates 5 pre-configured genre kits.
 *
 * These kits are provided as C++ data definitions. At runtime, the starter kit
 * subsystem discovers UUWGenreStarterKit data assets; these defaults can be
 * used to populate data assets from code, or they can be directly applied
 * if no editor-authored assets exist.
 *
 * Kit configurations reference existing primitive classes, game modes, and
 * subsystems from UEWorldsCore and its sub-modules.
 *
 * Usage:
 *   TArray<FUWStarterKitPrimitive> Prims;
 *   TArray<FUWStarterKitSubsystemConfig> Subs;
 *   UWDefaultStarterKits::BuildTycoonKit(Prims, Subs, ...);
 */
class UWGAMEPLAY_API UWDefaultStarterKits
{
public:
	UWDefaultStarterKits() = delete;

	// ========================================================================
	// Kit Construction
	// ========================================================================

	/**
	 * Populate a UUWGenreStarterKit with the Tycoon/Factory kit configuration.
	 * ResourceProcessing + Economy + BuildZone + progression unlocks.
	 */
	static void ConfigureTycoonKit(UUWGenreStarterKit* Kit);

	/**
	 * Populate a UUWGenreStarterKit with the Obby/Parkour kit configuration.
	 * Checkpoint + platforming primitives + Timer + Leaderboard.
	 */
	static void ConfigureObbyKit(UUWGenreStarterKit* Kit);

	/**
	 * Populate a UUWGenreStarterKit with the Simulator/Farming kit configuration.
	 * FarmPlot + Inventory + CropDatabase + Pet + Offline progression.
	 */
	static void ConfigureSimulatorKit(UUWGenreStarterKit* Kit);

	/**
	 * Populate a UUWGenreStarterKit with the Horror kit configuration.
	 * SecurityCamera + HidingSpot + darkness + tension.
	 */
	static void ConfigureHorrorKit(UUWGenreStarterKit* Kit);

	/**
	 * Populate a UUWGenreStarterKit with the Social Deduction kit configuration.
	 * Role assignment + voting + emergency meetings.
	 */
	static void ConfigureSocialDeductionKit(UUWGenreStarterKit* Kit);

	/**
	 * Convenience: configure a kit based on its KitID name.
	 * @return true if the KitID was recognized and kit was configured.
	 */
	static bool ConfigureKitByID(UUWGenreStarterKit* Kit, FName KitID);

	/**
	 * Get the list of all default kit IDs.
	 */
	static TArray<FName> GetAllDefaultKitIDs();

private:
	// ========================================================================
	// Primitive helpers
	// ========================================================================

	static FUWStarterKitPrimitive MakePrimitive(
		TSubclassOf<AActor> ActorClass,
		const FText& DisplayName,
		const FText& Description,
		FName Category);

	static FUWStarterKitSubsystemConfig MakeSubsystem(
		FName SubsystemName,
		const FText& Description,
		TMap<FName, FString> DefaultSettings = {});
};
