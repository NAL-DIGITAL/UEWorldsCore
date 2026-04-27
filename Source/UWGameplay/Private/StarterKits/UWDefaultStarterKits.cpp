// Copyright NALWorlds Team. All Rights Reserved.

#include "StarterKits/UWDefaultStarterKits.h"

// UWObjects primitives
#include "Objects/UWConveyorBelt.h"
#include "Objects/UWShopDisplay.h"
#include "Objects/UWCounter.h"
#include "Objects/UWGameTimer.h"
#include "Objects/UWPlatform.h"
#include "Objects/UWFallingPlatform.h"
#include "Objects/UWBouncePad.h"
#include "Objects/UWCheckpoint.h"
#include "Objects/UWTeleporter.h"
#include "Objects/UWEffectVolume.h"
#include "Objects/UWSpawner.h"
#include "Objects/UWFarmPlot.h"
#include "Objects/UWSprinkler.h"
#include "Objects/UWFishingSpot.h"
#include "Objects/UWDropper.h"
#include "Objects/UWPurchasePad.h"
#include "Objects/UWDropper.h"
#include "Objects/UWPurchasePad.h"

// UEWorldsCore primitives
#include "Primitives/UWZone.h"

// UWGameplay actors
#include "Building/UWBuildZone.h"
#include "Stealth/UWSecurityCamera.h"
#include "Stealth/UWAlarmTrigger.h"
#include "Stealth/UWLaserGridTrap.h"
#include "Stealth/UWHidingSpot.h"
#include "Horror/UWJumpscareVolume.h"
#include "Horror/UWHideSpot.h"

// UWAI actors
#include "Companion/UWPetCompanion.h"

// Game modes
#include "GameModes/UWCreatorGameMode.h"
#include "GameModes/UWRaceGameMode.h"
#include "Horror/UWHorrorGameMode.h"
#include "GameModes/UWGameModeBase.h"

// ============================================================================
// Helpers
// ============================================================================

FUWStarterKitPrimitive UWDefaultStarterKits::MakePrimitive(
	TSubclassOf<AActor> ActorClass,
	const FText& DisplayName,
	const FText& Description,
	FName Category)
{
	FUWStarterKitPrimitive Prim;
	Prim.ActorClass = ActorClass;
	Prim.DisplayName = DisplayName;
	Prim.Description = Description;
	Prim.Category = Category;
	return Prim;
}

FUWStarterKitSubsystemConfig UWDefaultStarterKits::MakeSubsystem(
	FName SubsystemName,
	const FText& Description,
	TMap<FName, FString> DefaultSettings)
{
	FUWStarterKitSubsystemConfig Sub;
	Sub.SubsystemName = SubsystemName;
	Sub.Description = Description;
	Sub.DefaultSettings = MoveTemp(DefaultSettings);
	return Sub;
}

// ============================================================================
// Kit ID Registry
// ============================================================================

TArray<FName> UWDefaultStarterKits::GetAllDefaultKitIDs()
{
	return {
		FName(TEXT("Tycoon")),
		FName(TEXT("Obby")),
		FName(TEXT("Simulator")),
		FName(TEXT("Horror")),
		FName(TEXT("SocialDeduction"))
	};
}

bool UWDefaultStarterKits::ConfigureKitByID(UUWGenreStarterKit* Kit, FName KitID)
{
	if (!Kit) { return false; }

	if (KitID == FName(TEXT("Tycoon")))             { ConfigureTycoonKit(Kit); return true; }
	if (KitID == FName(TEXT("Obby")))                { ConfigureObbyKit(Kit); return true; }
	if (KitID == FName(TEXT("Simulator")))           { ConfigureSimulatorKit(Kit); return true; }
	if (KitID == FName(TEXT("Horror")))              { ConfigureHorrorKit(Kit); return true; }
	if (KitID == FName(TEXT("SocialDeduction")))     { ConfigureSocialDeductionKit(Kit); return true; }

	return false;
}

// ============================================================================
// 1. TYCOON KIT
// ============================================================================

void UWDefaultStarterKits::ConfigureTycoonKit(UUWGenreStarterKit* Kit)
{
	if (!Kit) { return; }

	Kit->KitID = FName(TEXT("Tycoon"));
	Kit->DisplayName = NSLOCTEXT("UWStarterKits", "TycoonName", "Tycoon / Factory");
	Kit->Description = NSLOCTEXT("UWStarterKits", "TycoonDesc",
		"Build and manage a factory empire. Process resources through conveyor chains, "
		"sell products at shops, unlock new areas, and grow your economic empire. "
		"Features resource processing, economy system, building zones, and progression unlocks.");

	// Game Mode
	Kit->DefaultGameMode = AUWCreatorGameMode::StaticClass();
	Kit->GameModeSettings.Add(FName(TEXT("uw.Economy.Enabled")), TEXT("1"));
	Kit->GameModeSettings.Add(FName(TEXT("uw.Economy.StartingCurrency")), TEXT("500"));

	// --- Core Primitives (Tycoon Triad: Dropper -> Conveyor -> Collector zone with PurchasePad gating) ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWDropper::StaticClass(),
		NSLOCTEXT("UWStarterKits", "TycoonDropper", "Dropper"),
		NSLOCTEXT("UWStarterKits", "TycoonDropperDesc", "Periodically drops cash pickups onto a conveyor. Heart of the tycoon income loop. Supports offline progression."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWConveyorBelt::StaticClass(),
		NSLOCTEXT("UWStarterKits", "TycoonConveyor", "Conveyor Belt"),
		NSLOCTEXT("UWStarterKits", "TycoonConveyorDesc", "Transports drops from droppers into a collector zone. Chain multiple together for production lines."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWZone::StaticClass(),
		NSLOCTEXT("UWStarterKits", "TycoonCollectorZone", "Collector Zone"),
		NSLOCTEXT("UWStarterKits", "TycoonCollectorZoneDesc", "Place a UWCollectorComponent on this zone to deposit drops as currency for the owner. End point of the conveyor chain."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWPurchasePad::StaticClass(),
		NSLOCTEXT("UWStarterKits", "TycoonPurchasePad", "Purchase Pad"),
		NSLOCTEXT("UWStarterKits", "TycoonPurchasePadDesc", "Players step on the pad and pay to unlock walls, droppers, or upgrades. Chain pads via PrerequisitePadID for staged unlocks."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWShopDisplay::StaticClass(),
		NSLOCTEXT("UWStarterKits", "TycoonShop", "Shop Display"),
		NSLOCTEXT("UWStarterKits", "TycoonShopDesc", "Sells products to NPC customers or players. Connect to processing chain output for automated sales."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWCounter::StaticClass(),
		NSLOCTEXT("UWStarterKits", "TycoonCounter", "Counter"),
		NSLOCTEXT("UWStarterKits", "TycoonCounterDesc", "Tracks production counts and triggers events at milestones (e.g., unlock new area after producing 100 items)."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWGameTimer::StaticClass(),
		NSLOCTEXT("UWStarterKits", "TycoonTimer", "Timer"),
		NSLOCTEXT("UWStarterKits", "TycoonTimerDesc", "Controls processing cycle timing, delivery schedules, and timed events."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWBuildZone::StaticClass(),
		NSLOCTEXT("UWStarterKits", "TycoonBuildZone", "Build Zone"),
		NSLOCTEXT("UWStarterKits", "TycoonBuildZoneDesc", "Designates areas where players can place machines and expand their factory. Supports ownership and permissions."),
		FName(TEXT("Core"))));

	// --- Optional Primitives ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWZone::StaticClass(),
		NSLOCTEXT("UWStarterKits", "TycoonZone", "Zone"),
		NSLOCTEXT("UWStarterKits", "TycoonZoneDesc", "Defines regions for unlockable areas. Connect to a Counter to auto-unlock when production targets are met."),
		FName(TEXT("Optional"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWSpawner::StaticClass(),
		NSLOCTEXT("UWStarterKits", "TycoonSpawner", "Spawner"),
		NSLOCTEXT("UWStarterKits", "TycoonSpawnerDesc", "Spawns raw resources for collection. Use with a Timer for periodic deliveries."),
		FName(TEXT("Optional"))));

	// --- Subsystems ---
	Kit->RequiredSubsystems.Add(MakeSubsystem(
		FName(TEXT("Economy")),
		NSLOCTEXT("UWStarterKits", "TycoonEconomy", "Currency system for buying machines, selling products, and tracking wealth."),
		{ { FName(TEXT("uw.Economy.Enabled")), TEXT("1") } }));

	Kit->RequiredSubsystems.Add(MakeSubsystem(
		FName(TEXT("OfflineProgression")),
		NSLOCTEXT("UWStarterKits", "TycoonOffline", "Allows factories to produce while the player is offline. Earns idle income."),
		{ { FName(TEXT("uw.OfflineProgression.Enabled")), TEXT("1") } }));

	Kit->RequiredSubsystems.Add(MakeSubsystem(
		FName(TEXT("Inventory")),
		NSLOCTEXT("UWStarterKits", "TycoonInventory", "Player inventory for raw materials, processed goods, and machine upgrades.")));

	// --- Lua Template ---
	Kit->LuaTemplateScript = TEXT(
		"-- Tycoon Starter Kit: Dropper -> Conveyor -> Collector pattern\n"
		"uw.progress('Setting up tycoon factory...')\n"
		"\n"
		"-- Income source: dropper drops cash pickups every 1s\n"
		"local dropper = uw.spawn('/Script/UWObjects.UWDropper', -500, 0, 100)\n"
		"uw.set_property(dropper, 'DropClassPath', '/Script/UWObjects.UWPickup')\n"
		"uw.set_property(dropper, 'DropInterval', '1.0')\n"
		"uw.set_property(dropper, 'DropValue', '5.0')\n"
		"uw.set_property(dropper, 'bAutoStart', 'true')\n"
		"\n"
		"-- Transport: conveyor belt chain carries drops toward the collector\n"
		"local conv1 = uw.spawn('/Script/UWObjects.UWConveyorBelt', -200, 0, 0)\n"
		"local conv2 = uw.spawn('/Script/UWObjects.UWConveyorBelt', 100, 0, 0)\n"
		"\n"
		"-- Collector zone: deposits drops into the player's Cash currency.\n"
		"-- Add a UWCollectorComponent to this zone in the editor (DepositCurrency=Cash).\n"
		"local collectorZone = uw.spawn('/Script/UEWorldsCore.UWZone', 400, 0, 50)\n"
		"\n"
		"-- Purchase pad: players walk on it, pay 100 Cash, the gated dropper is revealed.\n"
		"local pad = uw.spawn('/Script/UWObjects.UWPurchasePad', 0, 300, 50)\n"
		"uw.set_property(pad, 'Cost', '100')\n"
		"uw.set_property(pad, 'CurrencyID', 'Cash')\n"
		"uw.set_property(pad, 'PadID', 'Tier1')\n"
		"\n"
		"-- Tracking and milestones\n"
		"local counter = uw.spawn('/Script/UWObjects.UWCounter', 0, 200, 100)\n"
		"uw.set_property(counter, 'TargetCount', '50')\n"
		"\n"
		"-- Signal chain: dropper -> conveyors -> counter (collector handles deposits via overlap)\n"
		"uw.connect(dropper, conv1)\n"
		"uw.connect(conv1, conv2)\n"
		"uw.connect(conv2, counter)\n"
		"uw.connect(pad, dropper)\n"
		"\n"
		"uw.progress('Tycoon factory ready! Add more droppers + purchase pads to expand.')\n"
	);

	// --- Tags ---
	Kit->Tags = { FName(TEXT("Tycoon")), FName(TEXT("Factory")), FName(TEXT("Economy")), FName(TEXT("Building")), FName(TEXT("Idle")) };

	// --- Players ---
	Kit->MinPlayers = 1;
	Kit->MaxPlayers = 32;
	Kit->bSupportsSinglePlayer = true;
	Kit->bSupportsMultiplayer = true;
}

// ============================================================================
// 2. OBBY / PARKOUR KIT
// ============================================================================

void UWDefaultStarterKits::ConfigureObbyKit(UUWGenreStarterKit* Kit)
{
	if (!Kit) { return; }

	Kit->KitID = FName(TEXT("Obby"));
	Kit->DisplayName = NSLOCTEXT("UWStarterKits", "ObbyName", "Obby / Parkour");
	Kit->Description = NSLOCTEXT("UWStarterKits", "ObbyDesc",
		"Build an obstacle course with checkpoints, moving platforms, bounce pads, "
		"and timed challenges. Players race through stages, competing for the fastest time "
		"on the leaderboard. Supports both solo practice and competitive racing.");

	// Game Mode
	Kit->DefaultGameMode = AUWRaceGameMode::StaticClass();
	Kit->GameModeSettings.Add(FName(TEXT("uw.Race.LapCount")), TEXT("1"));
	Kit->GameModeSettings.Add(FName(TEXT("uw.Race.CountdownCount")), TEXT("3"));

	// --- Core Primitives ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWPlatform::StaticClass(),
		NSLOCTEXT("UWStarterKits", "ObbyPlatform", "Moving Platform"),
		NSLOCTEXT("UWStarterKits", "ObbyPlatformDesc", "Platforms that move along waypoints. Use Loop, PingPong, or Triggered modes. Essential for dynamic obstacle sections."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWFallingPlatform::StaticClass(),
		NSLOCTEXT("UWStarterKits", "ObbyFalling", "Falling Platform"),
		NSLOCTEXT("UWStarterKits", "ObbyFallingDesc", "Platforms that collapse after a delay when stepped on. Creates urgency and timing challenges."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWBouncePad::StaticClass(),
		NSLOCTEXT("UWStarterKits", "ObbyBounce", "Bounce Pad"),
		NSLOCTEXT("UWStarterKits", "ObbyBounceDesc", "Launches players upward or in a direction. Great for vertical sections and gap crossings."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWCheckpoint::StaticClass(),
		NSLOCTEXT("UWStarterKits", "ObbyCheckpoint", "Checkpoint"),
		NSLOCTEXT("UWStarterKits", "ObbyCheckpointDesc", "Saves player progress. Place at the start of each stage so players respawn at the last reached checkpoint."),
		FName(TEXT("Core"))));

	// --- Optional Primitives ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWTeleporter::StaticClass(),
		NSLOCTEXT("UWStarterKits", "ObbyTeleporter", "Teleporter"),
		NSLOCTEXT("UWStarterKits", "ObbyTeleporterDesc", "Transports players between disconnected course sections. Use for shortcuts or secret paths."),
		FName(TEXT("Optional"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWEffectVolume::StaticClass(),
		NSLOCTEXT("UWStarterKits", "ObbyKillZone", "Effect Volume (Kill Zone)"),
		NSLOCTEXT("UWStarterKits", "ObbyKillZoneDesc", "Hazard zone that kills players on contact. Place below platforms to punish falls."),
		FName(TEXT("Optional"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWConveyorBelt::StaticClass(),
		NSLOCTEXT("UWStarterKits", "ObbyConveyor", "Conveyor Belt"),
		NSLOCTEXT("UWStarterKits", "ObbyConveyorDesc", "Pushes players in a direction. Use to create sliding floor challenges."),
		FName(TEXT("Optional"))));

	// --- Advanced Primitives ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWGameTimer::StaticClass(),
		NSLOCTEXT("UWStarterKits", "ObbyTimer", "Timer"),
		NSLOCTEXT("UWStarterKits", "ObbyTimerDesc", "Tracks stage completion time. Use as a countdown for timed challenges or as a stopwatch for speedruns."),
		FName(TEXT("Advanced"))));

	// --- Subsystems ---
	Kit->RequiredSubsystems.Add(MakeSubsystem(
		FName(TEXT("Leaderboard")),
		NSLOCTEXT("UWStarterKits", "ObbyLeaderboard", "Ranked scoreboards to track best completion times per stage and overall course."),
		{ { FName(TEXT("uw.Leaderboard.Enabled")), TEXT("1") } }));

	// --- Lua Template ---
	Kit->LuaTemplateScript = TEXT(
		"-- Obby Starter Kit: Checkpoint chain with timer\n"
		"uw.progress('Setting up obby course...')\n"
		"\n"
		"-- Spawn checkpoints in a line (stage markers)\n"
		"local cp1 = uw.spawn('/Script/UWObjects.UWCheckpoint', 0, 0, 50)\n"
		"local cp2 = uw.spawn('/Script/UWObjects.UWCheckpoint', 1000, 0, 50)\n"
		"local cp3 = uw.spawn('/Script/UWObjects.UWCheckpoint', 2000, 0, 50)\n"
		"local finish = uw.spawn('/Script/UWObjects.UWCheckpoint', 3000, 0, 50)\n"
		"\n"
		"-- Spawn obstacles between checkpoints\n"
		"local plat1 = uw.spawn('/Script/UWObjects.UWPlatform', 500, 0, 200)\n"
		"uw.set_property(plat1, 'MovementMode', 'PingPong')\n"
		"uw.set_property(plat1, 'MoveSpeed', '300')\n"
		"\n"
		"local fall1 = uw.spawn('/Script/UWObjects.UWFallingPlatform', 1500, 0, 300)\n"
		"uw.set_property(fall1, 'FallDelay', '1.5')\n"
		"\n"
		"local bounce = uw.spawn('/Script/UWObjects.UWBouncePad', 2500, 0, 50)\n"
		"uw.set_property(bounce, 'LaunchVelocity', '0,0,2000')\n"
		"\n"
		"-- Spawn kill zone below the course\n"
		"local killzone = uw.spawn('/Script/UWObjects.UWEffectVolume', 1500, 0, -500)\n"
		"\n"
		"-- Start timer\n"
		"local timer = uw.spawn('/Script/UWObjects.UWGameTimer', 0, 200, 100)\n"
		"uw.set_property(timer, 'TimerMode', 'Stopwatch')\n"
		"uw.set_property(timer, 'bAutoStart', 'true')\n"
		"\n"
		"uw.progress('Obby course ready! Add more platforms and obstacles between checkpoints.')\n"
	);

	// --- Tags ---
	Kit->Tags = { FName(TEXT("Obby")), FName(TEXT("Parkour")), FName(TEXT("Platformer")), FName(TEXT("Racing")), FName(TEXT("Speedrun")) };

	// --- Players ---
	Kit->MinPlayers = 1;
	Kit->MaxPlayers = 32;
	Kit->bSupportsSinglePlayer = true;
	Kit->bSupportsMultiplayer = true;
}

// ============================================================================
// 3. SIMULATOR / FARMING KIT
// ============================================================================

void UWDefaultStarterKits::ConfigureSimulatorKit(UUWGenreStarterKit* Kit)
{
	if (!Kit) { return; }

	Kit->KitID = FName(TEXT("Simulator"));
	Kit->DisplayName = NSLOCTEXT("UWStarterKits", "SimName", "Simulator / Farming");
	Kit->Description = NSLOCTEXT("UWStarterKits", "SimDesc",
		"Build a relaxing farming and life simulation. Plant and harvest crops, "
		"go fishing, care for pet companions, and sell produce at the shop. "
		"Features offline progression so your farm grows while you are away.");

	// Game Mode
	Kit->DefaultGameMode = AUWCreatorGameMode::StaticClass();
	Kit->GameModeSettings.Add(FName(TEXT("uw.Economy.Enabled")), TEXT("1"));
	Kit->GameModeSettings.Add(FName(TEXT("uw.Economy.StartingCurrency")), TEXT("200"));

	// --- Core Primitives ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWFarmPlot::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SimFarmPlot", "Farm Plot"),
		NSLOCTEXT("UWStarterKits", "SimFarmPlotDesc", "Plantable soil tile. Players interact to plant seeds, water, and harvest crops. Supports growth stages and crop rotation."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWSprinkler::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SimSprinkler", "Sprinkler"),
		NSLOCTEXT("UWStarterKits", "SimSprinklerDesc", "Automatically waters nearby farm plots in radius. Connect to a Timer for scheduled irrigation."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWFishingSpot::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SimFishingSpot", "Fishing Spot"),
		NSLOCTEXT("UWStarterKits", "SimFishingSpotDesc", "Interactive fishing location. Players cast and catch fish from a configured loot table. Place near water."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWShopDisplay::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SimShop", "Shop"),
		NSLOCTEXT("UWStarterKits", "SimShopDesc", "Buy seeds, tools, and sell harvested produce. Central hub for the farming economy."),
		FName(TEXT("Core"))));

	// --- Optional Primitives ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWPetCompanion::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SimPet", "Pet Companion"),
		NSLOCTEXT("UWStarterKits", "SimPetDesc", "A friendly pet that follows the player. Can be trained, fed, and helps with simple farm tasks."),
		FName(TEXT("Optional"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWZone::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SimZone", "Zone"),
		NSLOCTEXT("UWStarterKits", "SimZoneDesc", "Defines farm areas, pastures, and unlockable land expansions."),
		FName(TEXT("Optional"))));

	// --- Advanced Primitives ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWGameTimer::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SimTimer", "Timer"),
		NSLOCTEXT("UWStarterKits", "SimTimerDesc", "Controls crop growth cycles and seasonal events. Wire to sprinklers for automated farming."),
		FName(TEXT("Advanced"))));

	// --- Subsystems ---
	Kit->RequiredSubsystems.Add(MakeSubsystem(
		FName(TEXT("OfflineProgression")),
		NSLOCTEXT("UWStarterKits", "SimOffline", "Crops continue growing while offline. Returns show accumulated harvests on login."),
		{ { FName(TEXT("uw.OfflineProgression.Enabled")), TEXT("1") } }));

	Kit->RequiredSubsystems.Add(MakeSubsystem(
		FName(TEXT("Inventory")),
		NSLOCTEXT("UWStarterKits", "SimInventory", "Stores seeds, harvested crops, fish, and tools.")));

	Kit->RequiredSubsystems.Add(MakeSubsystem(
		FName(TEXT("Economy")),
		NSLOCTEXT("UWStarterKits", "SimEconomy", "Currency for buying seeds and selling produce. Tracks farm wealth."),
		{ { FName(TEXT("uw.Economy.Enabled")), TEXT("1") } }));

	// --- Lua Template ---
	Kit->LuaTemplateScript = TEXT(
		"-- Simulator Starter Kit: Basic farming loop\n"
		"uw.progress('Setting up farm...')\n"
		"\n"
		"-- Create a 3x3 grid of farm plots\n"
		"for row = 0, 2 do\n"
		"    for col = 0, 2 do\n"
		"        local x = col * 200\n"
		"        local y = row * 200\n"
		"        uw.spawn('/Script/UWObjects.UWFarmPlot', x, y, 0)\n"
		"    end\n"
		"end\n"
		"\n"
		"-- Sprinkler in the center of the grid\n"
		"local sprinkler = uw.spawn('/Script/UWObjects.UWSprinkler', 200, 200, 100)\n"
		"\n"
		"-- Fishing spot nearby\n"
		"local fishSpot = uw.spawn('/Script/UWObjects.UWFishingSpot', 800, 200, 0)\n"
		"\n"
		"-- Shop for selling produce\n"
		"local shop = uw.spawn('/Script/UWObjects.UWShopDisplay', -300, 200, 50)\n"
		"\n"
		"uw.progress('Farm ready! Plant seeds in the plots, water with the sprinkler, and sell at the shop.')\n"
	);

	// --- Tags ---
	Kit->Tags = { FName(TEXT("Simulator")), FName(TEXT("Farming")), FName(TEXT("Relaxing")), FName(TEXT("LifeSim")), FName(TEXT("Idle")) };

	// --- Players ---
	Kit->MinPlayers = 1;
	Kit->MaxPlayers = 16;
	Kit->bSupportsSinglePlayer = true;
	Kit->bSupportsMultiplayer = true;
}

// ============================================================================
// 4. HORROR KIT
// ============================================================================

void UWDefaultStarterKits::ConfigureHorrorKit(UUWGenreStarterKit* Kit)
{
	if (!Kit) { return; }

	Kit->KitID = FName(TEXT("Horror"));
	Kit->DisplayName = NSLOCTEXT("UWStarterKits", "HorrorName", "Horror / Survival Horror");
	Kit->Description = NSLOCTEXT("UWStarterKits", "HorrorDesc",
		"Build a terrifying horror experience. Security cameras patrol the halls, "
		"laser grids block escape routes, hiding spots offer brief respite, and "
		"jumpscares lurk around every corner. Features sanity system, darkness detection, "
		"and escalating tension through phased gameplay.");

	// Game Mode
	Kit->DefaultGameMode = AUWHorrorGameMode::StaticClass();
	Kit->GameModeSettings.Add(FName(TEXT("uw.Horror.MaxSurvivalTime")), TEXT("600"));
	Kit->GameModeSettings.Add(FName(TEXT("uw.Horror.SanityDrainRate")), TEXT("0.5"));
	Kit->GameModeSettings.Add(FName(TEXT("uw.Horror.ThreatSpawnInterval")), TEXT("30"));

	// --- Core Primitives ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWSecurityCamera::StaticClass(),
		NSLOCTEXT("UWStarterKits", "HorrorCamera", "Security Camera"),
		NSLOCTEXT("UWStarterKits", "HorrorCameraDesc", "Sweeping camera with detection cone. When a player is spotted, sends an alert signal to connected alarms."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWAlarmTrigger::StaticClass(),
		NSLOCTEXT("UWStarterKits", "HorrorAlarm", "Alarm Trigger"),
		NSLOCTEXT("UWStarterKits", "HorrorAlarmDesc", "Broadcasts alert to nearby AI threats. Activates for a duration when triggered by cameras or laser grids."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWHidingSpot::StaticClass(),
		NSLOCTEXT("UWStarterKits", "HorrorHidingSpot", "Hiding Spot"),
		NSLOCTEXT("UWStarterKits", "HorrorHidingSpotDesc", "Interactive hiding location. Players can enter to become invisible to threats. Supports limited occupancy."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWEffectVolume::StaticClass(),
		NSLOCTEXT("UWStarterKits", "HorrorEffectVol", "Effect Volume"),
		NSLOCTEXT("UWStarterKits", "HorrorEffectVolDesc", "Apply atmospheric effects: fog, darkness, cold. Use to create oppressive zones that drain sanity faster."),
		FName(TEXT("Core"))));

	// --- Optional Primitives ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWLaserGridTrap::StaticClass(),
		NSLOCTEXT("UWStarterKits", "HorrorLaserGrid", "Laser Grid Trap"),
		NSLOCTEXT("UWStarterKits", "HorrorLaserGridDesc", "Moving laser beams that detect intruders. Connect to alarms to alert threats when players cross."),
		FName(TEXT("Optional"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWJumpscareVolume::StaticClass(),
		NSLOCTEXT("UWStarterKits", "HorrorJumpscare", "Jumpscare Volume"),
		NSLOCTEXT("UWStarterKits", "HorrorJumpscareDesc", "Triggers a jumpscare effect when a player enters. One-shot or repeating with cooldown."),
		FName(TEXT("Optional"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWHideSpot::StaticClass(),
		NSLOCTEXT("UWStarterKits", "HorrorHideSpot", "Hide Spot (Horror)"),
		NSLOCTEXT("UWStarterKits", "HorrorHideSpotDesc", "Horror-specific hiding location with visibility detection and AI awareness integration."),
		FName(TEXT("Optional"))));

	// --- Advanced Primitives ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWSpawner::StaticClass(),
		NSLOCTEXT("UWStarterKits", "HorrorSpawner", "Threat Spawner"),
		NSLOCTEXT("UWStarterKits", "HorrorSpawnerDesc", "Spawns threat actors at configurable intervals. Use Wave mode for escalating horror phases."),
		FName(TEXT("Advanced"))));

	// --- Subsystems ---
	Kit->RequiredSubsystems.Add(MakeSubsystem(
		FName(TEXT("Stealth")),
		NSLOCTEXT("UWStarterKits", "HorrorStealth", "Stealth detection system: cameras, laser grids, and alarm propagation for threat AI."),
		{}));

	Kit->RequiredSubsystems.Add(MakeSubsystem(
		FName(TEXT("Environment")),
		NSLOCTEXT("UWStarterKits", "HorrorEnv", "Environment controls: perpetual night mode, fog density, and ambient darkness for horror atmosphere."),
		{
			{ FName(TEXT("uw.Environment.TimeOfDay")), TEXT("0.0") },
			{ FName(TEXT("uw.Environment.FogDensity")), TEXT("0.8") },
			{ FName(TEXT("uw.Environment.bLockTime")), TEXT("1") }
		}));

	// --- Lua Template ---
	Kit->LuaTemplateScript = TEXT(
		"-- Horror Starter Kit: Patrol + jumpscare setup\n"
		"uw.progress('Setting up horror environment...')\n"
		"\n"
		"-- Hallway with cameras\n"
		"local cam1 = uw.spawn('/Script/UWGameplay.UWSecurityCamera', 0, 0, 300)\n"
		"local cam2 = uw.spawn('/Script/UWGameplay.UWSecurityCamera', 1000, 0, 300)\n"
		"\n"
		"-- Alarm connected to cameras\n"
		"local alarm = uw.spawn('/Script/UWGameplay.UWAlarmTrigger', 500, 0, 200)\n"
		"uw.connect(cam1, alarm)\n"
		"uw.connect(cam2, alarm)\n"
		"\n"
		"-- Hiding spots along the hall\n"
		"local hide1 = uw.spawn('/Script/UWGameplay.UWHidingSpot', 300, 200, 50)\n"
		"local hide2 = uw.spawn('/Script/UWGameplay.UWHidingSpot', 700, -200, 50)\n"
		"\n"
		"-- Jumpscare volume near a corner\n"
		"local scare = uw.spawn('/Script/UWGameplay.UWJumpscareVolume', 500, 300, 50)\n"
		"\n"
		"-- Laser grid blocking an alternate path\n"
		"local laser = uw.spawn('/Script/UWGameplay.UWLaserGridTrap', 200, -400, 0)\n"
		"uw.connect(laser, alarm)\n"
		"\n"
		"-- Darkness zone\n"
		"local darkZone = uw.spawn('/Script/UWObjects.UWEffectVolume', 500, 0, 100)\n"
		"\n"
		"uw.progress('Horror setup complete! Players must evade cameras, hide from threats, and survive.')\n"
	);

	// --- Tags ---
	Kit->Tags = { FName(TEXT("Horror")), FName(TEXT("Survival")), FName(TEXT("Stealth")), FName(TEXT("Scary")), FName(TEXT("Dark")) };

	// --- Players ---
	Kit->MinPlayers = 1;
	Kit->MaxPlayers = 8;
	Kit->bSupportsSinglePlayer = true;
	Kit->bSupportsMultiplayer = true;
}

// ============================================================================
// 5. SOCIAL DEDUCTION KIT
// ============================================================================

void UWDefaultStarterKits::ConfigureSocialDeductionKit(UUWGenreStarterKit* Kit)
{
	if (!Kit) { return; }

	Kit->KitID = FName(TEXT("SocialDeduction"));
	Kit->DisplayName = NSLOCTEXT("UWStarterKits", "SocialName", "Social Deduction");
	Kit->Description = NSLOCTEXT("UWStarterKits", "SocialDesc",
		"Build an Among Us-style social deduction game. Players are assigned roles "
		"(Innocent vs Impostor), complete tasks in designated zones, report bodies, "
		"and vote to eject suspects. Features role assignment with information asymmetry, "
		"emergency meetings, and configurable voting phases.");

	// Game Mode - uses base mode with RoleAssignment subsystem
	Kit->DefaultGameMode = AUWGameModeBase::StaticClass();
	Kit->GameModeSettings.Add(FName(TEXT("uw.Roles.ImpostorCount")), TEXT("1"));
	Kit->GameModeSettings.Add(FName(TEXT("uw.Voting.DiscussionDuration")), TEXT("30"));
	Kit->GameModeSettings.Add(FName(TEXT("uw.Voting.VotingDuration")), TEXT("15"));

	// --- Core Primitives ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWZone::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SocialTaskZone", "Task Zone"),
		NSLOCTEXT("UWStarterKits", "SocialTaskZoneDesc", "Defines areas where players complete tasks. Each zone is a task location. Wire to a Counter to track completion."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWEffectVolume::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SocialVisionRestrict", "Vision Restrictor"),
		NSLOCTEXT("UWStarterKits", "SocialVisionRestrictDesc", "Limits player visibility within an area. Creates fog-of-war effect for ambush opportunities."),
		FName(TEXT("Core"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWSpawner::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SocialBodySpawner", "Body Discovery Point"),
		NSLOCTEXT("UWStarterKits", "SocialBodySpawnerDesc", "Spawns visual indicators when a player is eliminated. Triggers body report when another player interacts."),
		FName(TEXT("Core"))));

	// --- Optional Primitives ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWCounter::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SocialTaskCounter", "Task Counter"),
		NSLOCTEXT("UWStarterKits", "SocialTaskCounterDesc", "Tracks total task completion across all innocent players. When target reached, innocents win by tasks."),
		FName(TEXT("Optional"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWTeleporter::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SocialVent", "Vent (Teleporter)"),
		NSLOCTEXT("UWStarterKits", "SocialVentDesc", "Linked teleporter pair that impostors can use to move between rooms quickly. Restrict with RequiredTags."),
		FName(TEXT("Optional"))));

	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWSecurityCamera::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SocialCamera", "Security Camera"),
		NSLOCTEXT("UWStarterKits", "SocialCameraDesc", "Players can view camera feeds from a security room. Helps innocents track suspicious movement."),
		FName(TEXT("Optional"))));

	// --- Advanced Primitives ---
	Kit->RecommendedPrimitives.Add(MakePrimitive(
		AUWGameTimer::StaticClass(),
		NSLOCTEXT("UWStarterKits", "SocialMeetingTimer", "Meeting Timer"),
		NSLOCTEXT("UWStarterKits", "SocialMeetingTimerDesc", "Controls emergency meeting cooldown and voting phase timers."),
		FName(TEXT("Advanced"))));

	// --- Subsystems ---
	Kit->RequiredSubsystems.Add(MakeSubsystem(
		FName(TEXT("RoleAssignment")),
		NSLOCTEXT("UWStarterKits", "SocialRoles", "Server-authoritative role assignment with information asymmetry. Assigns Innocent/Impostor roles, manages visibility, and checks win conditions."),
		{ { FName(TEXT("uw.Roles.Enabled")), TEXT("1") } }));

	Kit->RequiredSubsystems.Add(MakeSubsystem(
		FName(TEXT("Voting")),
		NSLOCTEXT("UWStarterKits", "SocialVoting", "Discussion + voting + ejection flow for emergency meetings and body reports."),
		{
			{ FName(TEXT("uw.Voting.DiscussionDuration")), TEXT("30") },
			{ FName(TEXT("uw.Voting.VotingDuration")), TEXT("15") },
			{ FName(TEXT("uw.Voting.bRevealRoleOnEject")), TEXT("1") }
		}));

	// --- Lua Template ---
	Kit->LuaTemplateScript = TEXT(
		"-- Social Deduction Starter Kit: Roles + tasks + emergency meeting\n"
		"uw.progress('Setting up social deduction map...')\n"
		"\n"
		"-- Spawn task zones (rooms)\n"
		"local taskRoom1 = uw.spawn('/Script/UEWorldsCore.UWZone', 0, 0, 50)\n"
		"local taskRoom2 = uw.spawn('/Script/UEWorldsCore.UWZone', 1500, 0, 50)\n"
		"local taskRoom3 = uw.spawn('/Script/UEWorldsCore.UWZone', 0, 1500, 50)\n"
		"local taskRoom4 = uw.spawn('/Script/UEWorldsCore.UWZone', 1500, 1500, 50)\n"
		"\n"
		"-- Task completion counter (innocents win when all tasks done)\n"
		"local taskCounter = uw.spawn('/Script/UWObjects.UWCounter', 750, 750, 200)\n"
		"uw.set_property(taskCounter, 'TargetCount', '12')\n"
		"\n"
		"-- Wire zones to counter\n"
		"uw.connect(taskRoom1, taskCounter)\n"
		"uw.connect(taskRoom2, taskCounter)\n"
		"uw.connect(taskRoom3, taskCounter)\n"
		"uw.connect(taskRoom4, taskCounter)\n"
		"\n"
		"-- Vent system (impostor-only teleporters)\n"
		"local vent1 = uw.spawn('/Script/UWObjects.UWTeleporter', 200, 200, 0)\n"
		"local vent2 = uw.spawn('/Script/UWObjects.UWTeleporter', 1300, 1300, 0)\n"
		"uw.connect(vent1, vent2)\n"
		"\n"
		"-- Vision restriction in dark corridors\n"
		"local fogZone = uw.spawn('/Script/UWObjects.UWEffectVolume', 750, 0, 50)\n"
		"\n"
		"-- Emergency meeting button (central hub)\n"
		"-- The meeting button triggers StartVotingRound on the UWVotingSubsystem\n"
		"-- For now, wire a switch as a stand-in\n"
		"\n"
		"uw.progress('Social deduction map ready! Assign roles at match start.')\n"
	);

	// --- Tags ---
	Kit->Tags = { FName(TEXT("SocialDeduction")), FName(TEXT("AmongUs")), FName(TEXT("Mafia")), FName(TEXT("Werewolf")), FName(TEXT("Multiplayer")) };

	// --- Players ---
	Kit->MinPlayers = 4;
	Kit->MaxPlayers = 15;
	Kit->bSupportsSinglePlayer = false;
	Kit->bSupportsMultiplayer = true;
}
