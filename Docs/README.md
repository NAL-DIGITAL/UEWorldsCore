# UEWorldsCore Plugin

Tag-based game mechanics plugin for Unreal Engine 5.9. Universal world simulator foundation with composable, reusable primitives, signal routing, Worlds-as-Text (`*.uworld.json`), native UE 5.9 MCP tooling, and 11 game modes.

## Overview

UEWorldsCore is the foundation of the NALWorlds ecosystem. It provides:

- **32 Primitives** — modular building blocks (switches, doors, platforms, spawners, logic gates, etc.)
- **Signal System** — event routing between primitives with max depth 64 and per-chain dispatch budget (`1000`)
- **27 C++ Modules** — 25 runtime modules (character, combat, inventory, progression, AI, gameplay modes, UI, avatar, auto-label, emergent simulation) + `UWCreatorToolset` (Editor-only native UE 5.9 MCP) + `UWTests` (DeveloperTool)
- **GameplayTag Classification** — 2,933+ 3-axis tags (`TAG_TAXONOMY.md`, `TAG_TAXONOMY_COMPACT.md`)
- **HTTP API & Native UE 5.9 MCP** — PIE HTTP API on `localhost:8090` + Editor-time `UWCreatorToolset` on UE 5.9 Native MCP (`http://127.0.0.1:8000/mcp`)
- **Hardened Lua Scripting** — 34+ `uw.*` functions with preemptive bytecode instruction quotas (`LUA_MASKCOUNT`), memory cap, spawn rate-limiting, and deterministic `uw.seed`/`uw.random` PRNG
- **Worlds-as-Text & Save System** — `FUWWorldDocument` (`*.uworld.json`, `SchemaVersion = 2`, logical `uw:*` aliases, `FUWWorldStyleBible`, compressed `.uwld` binary)
- **Multiplayer & UE 5.9 Iris Ready** — PushModel dirty-marking + `GetLifetimeReplicatedProps` + ready-to-use Iris `FieldOfViewNetObjectPrioritizer` config (`IRIS_REPLICATION.md`)
- **11 Game Modes** — Deathmatch, CTF, KotH, Elimination, Race, BattleRoyale, Survival, TowerDefense, Sports, Creator, Horror

## Quick Start

### 1. Enable the Plugin

In your UE 5.9 project:
1. Copy `UEWorldsCore/` folder to `YourProject/Plugins/NAL/`
2. Edit `YourProject.uproject`, add:
   ```json
   {
     "Name": "UEWorldsCore",
     "Enabled": true,
     "TargetAllowList": ["Editor", "Game"]
   }
   ```
3. Regenerate Visual Studio project files
4. Rebuild the solution

### 2. Select a Game Mode

In your map's World Settings (Details panel):
- **Game Mode** dropdown → select from available modes (e.g., `UWDeathmatchGameMode`)
- Save the map

### 3. Place Primitives

In the Level Editor:
1. Search for primitive class: `UW_Switch`, `UW_Door`, `UW_Platform`, etc.
2. Drag into level
3. Configure properties in Details panel (SwitchType, Cooldown, etc.)
4. Wire them together using the Signal System (see below)

### 4. Test in PIE

Press **Play** to start Play-in-Editor. The HTTP server starts automatically on port 8090.

## Modules

### UEWorldsCore (Core)

Primitives base class, signal routing, gameplay tags, subsystems, object pooling, deferred task system, tick rate optimization via significance, Lua runtime, and HTML-based scripting UI.

### UWCreator (Editor & World)

World serialization (`FUWWorldDocument`), HTTP API server, undo/redo command history, taxonomy mesh classification, auto-wrapper (mesh → tagged actor), and tag mapping rules.

### UWTaxonomy (Auto-Wrapping)

Classifies static meshes using vision models (Florence-2, Molmo2) and returns recommended actor classes and tags. Auto-wraps meshes into fully-configured actors.

### UWCharacter (Player Control)

`AUWCharacter` (ALS-based Advanced Locomotion), GAS ability system, health/stamina/energy metrics, modifier system (buffs/debuffs), input mappings, avatar customization, and third-person camera.

### UWCombat (Damage & Weapons)

Multi-layer damage pipeline: health → shield → bleed status. Weapon component with ranged/melee modes. Projectiles with impact effects. Melee combos with per-limb damage zones. GAS ability integration. Custom effect context and effect ordering.

### UWInventory (Items & Equipment)

Item definitions and properties. Equipment slots (head, chest, hands, feet, back, accessory). Crafting recipes. Loot tables with rarity tiers. QuickBar for active items. Network replication.

### UWProgression (Advancement)

Quest system with branching objectives and rewards. Achievements with progress tracking. XP/leveling curves. Economy subsystem with save/load. Reputation factions. Daily reward calendars. Game passes (battle pass style).

### UWObjects (32 Primitives)

All primitive implementations. Use `/Script/UWObjects.UW<Name>` class paths. See PRIMITIVES.md for full reference.

### UWEnvironment (World State)

Day/night cycle system. Biome definitions (desert, forest, tundra, etc.). In-world calendar with seasonal effects. Environmental hazards (lava, poison gas, radiation).

### UWGameplay (Game Modes & Scoring)

11 game mode implementations. Match flow (pre-match, active, post-match). Scoring system with point multipliers and streaks. Team management (red/blue/free-for-all). Vehicle parts health tracking. Mutator system for rules modification. Leaderboards (per-season, all-time, weekly).

### UWAI (AI Agents & Behavior)

5-tier cognitive architecture for NPCs:
1. **Perception** — what the NPC sees (vision, sound, smell cones)
2. **Memory** — what it remembers (recent events, learned locations)
3. **Planning** — RPAI GOAP task generation
4. **Action** — MassEntity-based execution on thousands of NPCs
5. **Adaptation** — director system adjusts difficulty/behavior based on player performance

Includes RPAI integration, Mass Entity for large crowds, smart location system, influence maps, boss phase management, and behavior director.

### UWSocial (Dialogue & Interaction)

Dialogue trees with branching conversations. NPC relationship tracking. Social features (guilds, clans). Moderation tools.

### UWAnimation (Motion Capture & Procedural)

ML-powered motion capture via NNE (Neural Network Engine). Auto-selects montages based on gameplay tags. Blend space generation. Procedural animation fallback.

### UWFlowNodes (Visual Scripting)

18+ FlowGraph nodes for level scripting without code:
- **Branch** — conditional flow
- **AddScore** — modify player/team score
- **ApplyEffect** — apply status effect (stun, slow, heal)

### Additional Runtime, Editor & Test Modules (12 modules)

- **UWAutoLabel** — 6-stage asset auto-labelling cascade (heuristic affordance probes, PBR sampler, DBSCAN scene analyzer, share-cache tier, decoupled local vision via `IUWLocalVisionClassifierFeature` `IModularFeature`)
- **UWAvatar / UWAvatarUI** — VRM avatar profile, customization data, and CommonUI editor widgets
- **UWSimulation / UWMaterial / UWBio / UWPsych / UWEcoSim / UWMacroEconomy** — universal emergent simulation suite (director/scheduler, material phase transitions, physiology, OCEAN/Plutchik/OCC psychology, Lotka-Volterra chunk ecology, Vic3-style macro market)
- **UWSimHarness** — headless deterministic simulation harness with machine-parseable `DIAG` output
- **UWCreatorToolset** *(Editor-only, UE 5.9 Native MCP)* — `UToolsetDefinition` exposing `ListWorldDocuments`, `ValidateWorldDocument`, `ResolvePrimitiveAlias`, `ListPrimitiveAliases`, `QueryTaxonomyTags`, `InspectEditorWorldSignals`, `ExportEditorWorldToJson` over `ModelContextProtocol` (`:8000/mcp`)
- **UWTests** *(DeveloperTool)* — headless automation test suite linking all 25 runtime modules (+ `UWCreatorToolset` in Editor) with cross-platform RFC 6234 SHA-256 verification
- **Counter** — increment/decrement counter
- **Delay** — wait N seconds
- **EndMatch** — finish match
- **Gate** — pass/block signal
- **GenerateDungeon** — procedural room generation
- **Notification** — HUD popup message
- **OnZoneEvent** — trigger on zone enter/exit
- **PlayCinematic** — play sequence
- **Random** — random choice
- **SpawnActor** — instantiate at location
- **StartMatch** — begin match
- **TeleportPlayer** — move player to location
- **Character** — character attribute queries
- **Inventory** — item operations
- **Quest** — quest progression
- **Primitive** — primitive signal dispatch

### UWCommonUI (User Interface)

HUD with health/ammo/score overlays. Scoreboard display. Pause menu. Inventory UI widget. Quest log widget. Widget Controller pattern for decoupled data binding. CommonUI framework + LGUI integration.

### UWTests (Test Suite)

Automation tests (DeveloperTool module) covering all subsystems. Run via **Window > Test Automation**.

## Signal System

The Signal System is the nerve center of primitives. It enables level designers to create complex logic without code.

### FUWSignalPayload

Signals carry rich data:

```cpp
struct FUWSignalPayload
{
    FName SignalName;           // "Activated", "Deactivated", "Triggered", etc.
    float Value;                // Numeric data (counter value, weight, etc.)
    FVector Location;           // Spatial context (where did it happen?)
    AActor* RelatedActor;       // Who triggered it?
    bool bBoolValue;            // On/off state
    FGameplayTagContainer Tags; // State tags
    TMap<FName, float> CustomFloats;   // Extra numeric data
    TMap<FName, FString> CustomStrings; // Extra string data
};
```

### How to Wire Primitives

1. **In Editor:**
   - Select source primitive (e.g., Switch)
   - In Details > **Connected Primitives**, add target primitive (e.g., Door)
   - On map load, the connection is established

2. **Via HTTP API:**
   ```bash
   curl -s -X POST http://localhost:8090/api/connect \
     -H "Content-Type: application/json" \
     -d '{"sourceId":"Switch_1","targetId":"Door_1"}'
   ```

3. **Programmatically (C++):**
   ```cpp
   AUWSwitch* Switch = GetSwitch();
   AUWDoor* Door = GetDoor();
   Switch->ConnectedPrimitives.Add(Door);
   ```

### Common Wiring Patterns

| Pattern | Description |
|---------|-------------|
| `Switch → Door` | Press switch, door opens/closes |
| `PressurePlate → Platform` | Stand on plate, platform activates |
| `Counter(target=3) ← Pickup×3` | Collect 3 pickups, counter fires |
| `LogicGate(AND) ← [Switch1, Switch2] → Door` | Both switches required to open |
| `Timer(30s) → Spawner` | Wave spawn every 30 seconds |
| `LaserEmitter → LaserMirror → LaserMirror → PressurePlate` | Beam puzzle mechanic |
| `SequenceLock ← [Switch1, Switch2, Switch3]` | Correct order unlocks |

### Max Depth

Signal chains have a maximum depth of **64 hops**. Deeper chains are blocked to prevent infinite loops.

## Lua Scripting API

Use Lua to script world behavior, query actors, and manipulate game state. Full reference: see **LUA_API.md**.

Quick example:

```lua
-- Spawn a switch at location
local switch_id = uw.spawn("/Script/UWObjects.UWSwitch", 100, 0, 50)

-- Rotate it
uw.rotate(switch_id, 0, 45, 0)

-- Set property
uw.set_property(switch_id, "SwitchType", "Toggle")

-- Spawn a door
local door_id = uw.spawn("/Script/UWObjects.UWDoor", 200, 0, 50)

-- Connect them
uw.connect(switch_id, door_id)

-- Send progress to AI Editor UI
uw.progress("Level setup complete!")
```

Security: IO, OS, and Debug Lua libraries are disabled. Only `uw.*` functions are accessible.

## HTTP API Reference

The HTTP API (port 8090) lets external tools (AI editors, web dashboards, etc.) control UE worlds.

**IMPORTANT:** The server only runs during **Play-in-Editor (PIE)**. Start a play session first.

### World & Actors

| Endpoint | Method | Purpose |
|----------|--------|---------|
| `/api/world` | GET | Export entire world as FUWWorldDocument JSON |
| `/api/world` | POST | Replace world from JSON payload |
| `/api/schema` | GET | Full JSON schema of all spawnable classes + properties |
| `/api/catalog` | GET | Brief class list (name, parent, tags) |
| `/api/actors` | POST | Spawn actor (body: `{"classPath":"...", "location":{...}, "properties":{...}}`) |
| `/api/actors/{id}` | GET | Get single actor details |
| `/api/actors/{id}` | PATCH | Update transform/properties (body: `{"location":{...}, "properties":{...}}`) |
| `/api/actors/{id}` | DELETE | Delete actor |
| `/api/connect` | POST | Connect two primitives (body: `{"sourceId":"...", "targetId":"..."}`) |
| `/api/batch` | POST | Execute batch of commands (array of spawn/delete/patch ops) |
| `/api/undo` | POST | Undo last command |
| `/api/redo` | POST | Redo last undone command |
| `/api/history` | GET | Command history summary |

### Taxonomy (Auto-Wrapping)

| Endpoint | Method | Purpose |
|----------|--------|---------|
| `/api/taxonomy/classify` | GET | Classify mesh path, return tags + recommended class |
| `/api/taxonomy/wrap` | POST | Auto-wrap mesh into tagged actor |
| `/api/taxonomy/rules` | GET | List all taxonomy rules |
| `/api/taxonomy/rules` | POST | Register new rule at runtime |
| `/api/taxonomy/mappings` | GET | Tag → property mappings |

### Game State

| Endpoint | Method | Purpose |
|----------|--------|---------|
| `/api/game/state` | GET | Time, FPS, player count, match state, map name |
| `/api/game/mode` | GET | Current game mode config |
| `/api/game/set-mode` | POST | Change mode (takes effect next map load) |
| `/api/game/scores` | GET | Player/team scores |
| `/api/game/quests` | GET | Active quests + progress |

### Player & Observer

| Endpoint | Method | Purpose |
|----------|--------|---------|
| `/api/player/status` | GET | Player location, health, inventory |
| `/api/player/move-to` | POST | Move player to location via NavMesh (polls until arrival) |
| `/api/player/look-at` | POST | Point camera at target |
| `/api/player/interact` | POST | Interact with nearby actor |
| `/api/player/use-ability` | POST | Activate ability by tag |
| `/api/player/attack` | POST | Attack target actor |
| `/api/observer/spawn` | POST | Create free-flying spectator camera |
| `/api/observer/move-to` | POST | Move spectator to location |
| `/api/observer/screenshot` | GET | Capture screen as Base64 PNG |
| `/api/observer/status` | GET | Spectator position/rotation |
| `/api/observer` | DELETE | Destroy spectator |

### Example: Spawn & Connect

```bash
# Start a play session first (PIE)

# Spawn switch
curl -s -X POST http://localhost:8090/api/actors \
  -H "Content-Type: application/json" \
  -d '{
    "classPath": "/Script/UWObjects.UWSwitch",
    "location": {"x": 300, "y": 0, "z": 50},
    "properties": {
      "SwitchType": {"type": "string", "value": "Toggle"}
    }
  }'
# Response: {"success": true, "actorId": "Actor_0"}

# Spawn door
curl -s -X POST http://localhost:8090/api/actors \
  -H "Content-Type: application/json" \
  -d '{
    "classPath": "/Script/UWObjects.UWDoor",
    "location": {"x": 600, "y": 0, "z": 50}
  }'
# Response: {"success": true, "actorId": "Actor_1"}

# Connect switch to door
curl -s -X POST http://localhost:8090/api/connect \
  -H "Content-Type: application/json" \
  -d '{"sourceId": "Actor_0", "targetId": "Actor_1"}'
```

### API Pitfalls

| Gotcha | Fix |
|--------|-----|
| **location/rotation as arrays** | Use objects: `{"x":0, "y":0, "z":0}`, NOT `[0, 0, 0]` |
| **sourceId/targetId missing** | Use camelCase, NOT snake_case |
| **batch format wrong** | Put fields directly in command, NOT in nested `data` object |
| **properties malformed** | Use `{"PropName": {"type": "string", "value": "..."}}` |
| **No server running** | HTTP server only starts in PIE, not in editor alone |
| **Nested JSON quoting fails** | Use `curl -d @file.json` instead of inline -d |

## Game Modes

### Deathmatch

Free-for-all elimination. Last player standing wins. Configure via:
- `ScoreLimit` — points to win
- `TimeLimit` — match duration in seconds
- `SpawnPoints` — array of player spawn locations

Class: `/Script/UWGameplay.UWDeathmatchGameMode`

### Capture The Flag (CTF)

Two teams, capture enemy flag and return to base. Requires:
- `2× FlagBase` primitives (red team, blue team)
- `2× FlagSpawn` volumes (flag spawn locations)
- Team-based scoring

Class: `/Script/UWGameplay.UWCaptureTheFlagGameMode`

### King of the Hill (KotH)

Control the hill zone longest. Requires:
- `UWZone` primitive (the hill)
- Configure `ScoreLimitToWin` (default 250 points)
- Configure `PointsPerSecond` (default 1 per team per second controlling)

Class: `/Script/UWGameplay.UWKingOfTheHillGameMode`

### Elimination

Team vs. team, elimination-style. Each player has N lives. Last team standing wins the round. Requires:
- `SpawnPoints` for each team
- Configure `RoundsToWin` (e.g., 5 rounds)
- Configure `LivesPerRound` (e.g., 3 lives)

Class: `/Script/UWGameplay.UWEliminationGameMode`

### Race

Lap-based racing. Collect checkpoints in order, finish fastest. Requires:
- `UWCheckpoint` primitives (ordered along race track)
- `UWGoalVolume` (finish line)
- Configure `LapCount` and `CountdownTime`

Class: `/Script/UWGameplay.UWRaceGameMode`

### Battle Royale

Last survivor wins. Map shrinks over time, dealing damage outside safe zone. Requires:
- Safe zone volumes that shrink
- Spawn points around map perimeter
- Configure `ShrinkInterval` and `DamageOutside`

Class: `/Script/UWGameplay.UWBattleRoyaleGameMode`

### Survival

Waves of enemies. Survive as long as possible. Requires:
- `UWSpawner` primitives (enemy spawn locations)
- Configure `WaveCount` and `Difficulty` scaling
- Optional turret placement zones

Class: `/Script/UWGameplay.UWSurvivalGameMode`

### Tower Defense

Defend lanes from waves of enemies. Place towers, earn gold, level up. Requires:
- `UWTDLane` primitives (paths for enemies)
- `UWTowerBase` primitives (tower placement spots)
- Configure `WaveConfig` (spawn rates, enemy types)

Class: `/Script/UWGameplay.UWTowerDefenseGameMode`

### Sports (Soccer/Basketball)

Team sport with ball physics. Score by moving ball into goal zone. Requires:
- `UWBall` primitive (game object)
- Goal zones (team-colored)
- Player/AI teammates

Class: `/Script/UWGameplay.UWSportsGameMode`

### Creator Mode

Sandbox mode. No match state, no scoring. Free building and testing. Used by AI Editor.

Class: `/Script/UWGameplay.UWCreatorGameMode`

## World Document Format

Worlds are serialized to/from JSON as `FUWWorldDocument`:

```json
{
  "metadata": {
    "worldName": "My Level",
    "author": "Level Designer",
    "formatVersion": 1,
    "gameModeClass": "/Script/UWGameplay.UWDeathmatchGameMode",
    "worldTags": ["UW.World.Indoor", "UW.Difficulty.Medium"]
  },
  "actors": [
    {
      "actorID": "Switch_1",
      "classPath": "/Script/UWObjects.UWSwitch",
      "location": [100, 200, 50],
      "rotation": [0, 90, 0],
      "scale": [1, 1, 1],
      "properties": {
        "SwitchType": {"type": "string", "value": "Toggle"},
        "Cooldown": {"type": "float", "value": 0.5}
      },
      "tags": ["UW.State.Primitive.Active"]
    },
    {
      "actorID": "Door_1",
      "classPath": "/Script/UWObjects.UWDoor",
      "location": [300, 200, 50],
      "rotation": [0, 0, 0],
      "scale": [1, 1, 1],
      "properties": {
        "DoorType": {"type": "string", "value": "Swing"}
      },
      "tags": []
    }
  ],
  "connections": [
    {
      "sourceActorID": "Switch_1",
      "targetActorID": "Door_1",
      "signalName": "Activated"
    }
  ]
}
```

Load via `/api/world` POST or `UUWWorldSerializer::LoadWorld()`.

## Tag Taxonomy

All gameplay tags use the `UW.` prefix with 3-5 segments: `UW.Domain.Subdomain.Leaf`.

Examples:
- `UW.State.Primitive.Active`
- `UW.Ability.Combat.Melee`
- `UW.Item.Equipment.Armor`
- `UW.Quest.Story.Main`

Full reference: `docs/TAG_TAXONOMY_COMPACT.md` (2,933+ tags across 40 files).

## Architecture Patterns

### Entity-Component-System (ECS)

Primitives (actors) are relatively lightweight. Complex behavior is via components:
- `UUWAttributeComponent` — health, stamina, mana
- `UUWInventoryComponent` — items and equipment
- `UUWCombatComponent` — weapon state and damage handling
- `UUWNetworkOptimizationComponent` — network bandwidth reduction

### Three-Axis Classification

Every object is tagged on three axes:

1. **Taxonomy** (what IS it?) — `UW.Taxonomy.Primitive.Switch`
2. **Property** (what HAS it?) — `UW.Property.Interactive`
3. **Affordance** (what CAN it do?) — `UW.Affordance.Toggle`

Query via gameplay tag matching for flexible, extensible behavior.

### Subsystem Layering

- **GameInstance subsystems** — persist across maps (Progression, Inventory, etc.)
- **World subsystems** — reset per map (AI, Spawning, Environment, etc.)
- **Pawn subsystems** — per-character (Combat, Input, etc.)

## Conventions

- Class names: `AUW<Name>` for actors, `UUW<Name>` for components/subsystems
- Tag format: `UW.Domain.Subdomain.Leaf` (PascalCase, 3-5 segments, max 5)
- Declared tags: `extern UEWORLDSCORE_API FNativeGameplayTag` in `namespace UWTags`
- ClassPath format: `/Script/UWObjects.UW<Name>` for HTTP API
- No leading underscore in function names (follows UE convention)
- Replicated properties on actors (multiplayer-ready by default)

## Further Reading

- **PRIMITIVES.md** — Complete reference for all 32 primitive classes, properties, and signal behavior
- **TESTING.md** — Headless automation testing: how to run the suite, and the engine behaviours that make a test lie to you (dropped `Execute_*` calls, rootless actors, empty gameplay tags)
- **PERFORMANCE.md** — What has actually been profiled, the before/after numbers, and the measure-first method
- **LUA_API.md** — Full Lua scripting API with 35+ functions, examples, and security model
- **TAG_TAXONOMY_COMPACT.md** — Condensed version of 2,933 gameplay tags for AI context
- **TAG_TAXONOMY.md** — Full annotated taxonomy (40 files, comprehensive reference)
- Source code: `/Source/` directory organized by module (UWCreator, UWCharacter, UWCombat, etc.)

## License & Contributing

This is the open-source core of NALWorlds. Check the repository for license and contribution guidelines.
