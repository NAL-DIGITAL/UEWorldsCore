# UE Worlds Core

> Tag-based, composable world building framework for Unreal Engine 5.7

[![Version](https://img.shields.io/badge/version-0.4.0--beta-blue)]()
[![Engine](https://img.shields.io/badge/Unreal_Engine-5.7-black)]()
[![License](https://img.shields.io/badge/license-proprietary-red)]()

UEWorldsCore is a modular plugin that provides the foundational systems for building interconnected multiplayer worlds. It is designed around three principles: **tag-based mechanics** (GameplayTags drive all behavior), **composable atomic modules** (mix and match systems freely), and **extensibility** (level authors subclass and extend via GameFeatures).

---

## Modules

| Module | Purpose | Headers | Key Classes |
|--------|---------|---------|-------------|
| **UEWorldsCore** | Infrastructure — primitives, subsystems, serialization, taxonomy | 33 | `UUWSubsystem`, `AUWPrimitive`, `UWWorldSerializer` |
| **UEWorldsGameplay** | Gameplay systems — character, combat, economy, quests, social | 110 | `AUWCharacter`, `UUWEconomySubsystem`, `AUWGameModeBase` |
| **UWFlowNodes** | Visual scripting — 19 FlowGraph nodes for level logic | 19 | `UUWFlowNode_SpawnActor`, `UUWFlowNode_Quest` |
| **UWCommonUI** | HUD and widgets — scoreboard, inventory, quest tracker | 8 | `UUWHUDSubsystem`, `UUWHUDWidget` |

**311 source files, ~61K lines of C++**

---

## Features

### Core Infrastructure

<details>
<summary><b>Primitive System</b> — Tag-driven interactive objects with signal routing</summary>

Every gameplay object inherits from `AUWPrimitive`, which provides:
- **GameplayTag identity** — each primitive is classified by tags (`UW.Object.Door`, `UW.Object.Switch`, etc.)
- **Signal System** — primitives send/receive `FUWSignalPayload` via named connections
- **State management** — replicated activation state with configurable trigger conditions
- **Editor integration** — primitives are serialized to/from JSON via the World Document format

16 built-in primitives:

| Primitive | Description |
|-----------|-------------|
| `AUWDoor` | Openable barrier with lock support |
| `AUWSwitch` | Toggle/momentary switch with signal output |
| `AUWPlatform` | Moving platform with waypoint paths |
| `AUWPressurePlate` | Weight-activated trigger |
| `AUWTeleporter` | Instant player transport |
| `AUWSpawner` | Configurable actor spawning |
| `AUWPickup` | Collectible items |
| `AUWCounter` | Accumulates signals, fires at threshold |
| `AUWLogicGate` | AND/OR/NOT/XOR logic operations |
| `AUWGameTimer` | Countdown/stopwatch with events |
| `AUWCheckpoint` | Player respawn points |
| `AUWEffectVolume` | Area-of-effect zones |
| `AUWDestructibleObject` | Breakable geometry |
| `AUWCinematicTrigger` | Level Sequence playback |
| `AUWPatrolPath` | AI navigation waypoints |
| `AUWWater` | Swim zone with buoyancy |

</details>

<details>
<summary><b>Creator System</b> — HTTP API for AI-powered world editing</summary>

The Creator module exposes a REST API on `localhost:8080` for external tools (AI agents, editor extensions):

- **Spawn/Delete/Transform** actors via HTTP
- **World Document** load/save (JSON format with `FUWActorRecord`, `FUWComponentRecord`)
- **Undo/Redo** via command history pattern
- **Batch operations** for multi-actor edits
- **Schema Generator** — auto-generates JSON Schema from UE Reflection for any UCLASS

Key endpoints: `/api/spawn`, `/api/delete`, `/api/transform`, `/api/world`, `/api/undo`, `/api/redo`, `/api/taxonomy/*`

</details>

<details>
<summary><b>Taxonomy System</b> — Automatic mesh classification and actor wrapping</summary>

Three-axis classification for every asset:
- **Taxonomy** (what IS it) — `UW.Taxonomy.Furniture.Chair`
- **Property** (what HAS it) — `UW.Property.Material.Wood`
- **Affordance** (what CAN it do) — `UW.Affordance.Sittable`

The `UWMeshClassifier` analyzes geometry and materials to auto-classify meshes. The `UWAutoWrapper` converts raw static meshes into fully tagged gameplay actors in a single call.

</details>

<details>
<summary><b>Save System</b> — Component-based persistence via IUWSaveable</summary>

Any actor implementing `IUWSaveable` is automatically serialized by `UWSaveSubsystem`. The save format is based on `UWSaveGame` with slot management and versioning.

</details>

### Gameplay Systems

<details>
<summary><b>Character</b> — ALS-based character with GAS integration</summary>

`AUWCharacter` extends ALS (`AAlsCharacter`) and integrates:
- **Gameplay Ability System** — `UUWAbilitySystemComponent`, `UUWAttributeSet` (Health, Stamina, Speed)
- **Camera system** — First-person, third-person, spectator modes with smooth transitions
- **Photo mode** — Free camera with filters and screenshot capture
- **Components** — Fall damage, ragdoll, damage feedback, aggro, significance-based LOD

</details>

<details>
<summary><b>Combat</b> — Weapons, projectiles, and melee</summary>

- `UUWWeaponComponent` — Equippable weapon with fire modes (auto, semi, burst)
- `UUWMeleeAttack` — Trace-based melee with combo support
- `AUWProjectile` — Replicated projectile with hit detection
- `UUWWeaponData` — Data asset for weapon configuration (stats, visuals, audio)
- Damage types via `UWDamageTypes.h` with GameplayTag-based classification

</details>

<details>
<summary><b>Economy</b> — Currencies, shop, trading, game passes</summary>

`UUWEconomySubsystem` manages:
- Multiple currency types with balance tracking
- Rotating shop with categories and bundles
- Player-to-player trading with offer/accept/decline flow
- Daily rewards with streak bonuses
- Game passes and subscription tiers
- Full transaction history

</details>

<details>
<summary><b>Game Modes</b> — 5 competitive modes + creator mode</summary>

All modes inherit from `AUWGameModeBase` with shared `AUWGameStateBase` and `AUWPlayerState`:

| Mode | Description |
|------|-------------|
| `AUWDeathmatchGameMode` | FFA / Team deathmatch |
| `AUWCaptureTheFlagGameMode` | Flag capture with carriers and returns |
| `AUWKingOfTheHillGameMode` | Zone control with contested states |
| `AUWEliminationGameMode` | Round-based elimination |
| `AUWRaceGameMode` | Checkpoint racing with countdown |
| `AUWCreatorGameMode` | Free-fly editor mode for world building |

</details>

<details>
<summary><b>Inventory & Quests</b></summary>

- `UUWInventoryComponent` — Slot-based inventory with weight/stacking
- `UUWItem` — Base item with equip requirements and GameplayTag classification
- `UUWQuestComponent` — Quest tracking with objectives and rewards
- `UUWQuestGenerator` — Procedural quest generation from templates

</details>

<details>
<summary><b>Social</b> — Chat, groups, moderation, trust system</summary>

- `UUWChatSubsystem` — Text chat with channels and filtering
- `UUWGroupSubsystem` — Party/group management
- `UUWVoiceChatSubsystem` — Proximity and channel-based voice
- `UUWModerationSubsystem` — Reports, bans, mutes, chat filtering
- `UUWTrustTracker` — Reputation system (5 tiers: Untrusted → Veteran) based on weighted factors
- `UUWEmoteComponent` — Emote playback
- `UUWNameplateComponent` — Overhead player info
- `UUWPersonalSpaceComponent` — Proximity-based comfort system

</details>

<details>
<summary><b>Environment</b> — Day/night, weather, music, hazards</summary>

- `AUWDayNightCycle` — Sun/moon positioning with time-of-day control
- `UUWWeatherSubsystem` — Weather types with transitions
- `UUWCalendarSubsystem` — In-game date/season system
- `UUWBGMSubsystem` — Layered background music with transitions
- `AUWHazardVolume` — Damage zones (fire, poison, etc.)
- `AUWLaunchPad` — Physics impulse pad
- `AUWMovingHazard` — Mobile hazards with patrol paths

</details>

<details>
<summary><b>Metaverse</b> — Multi-world infrastructure</summary>

- `UUWInstanceSubsystem` — World instance creation, joining, permissions
- `UUWLevelLoader` — Runtime PAK file mounting and level streaming
- `UUWLevelPackager` — Level packaging for distribution
- `UUWLevelService` — HTTP client for world upload/download
- `UUWWorldPermissions` — Trust-based and game-pass-based access control
- `UUWSharedWorldStateSubsystem` — Cross-instance state synchronization
- `AUWPortal` — In-world portal to other instances
- `AUWWorldGate` — World hub gateway with info display

</details>

### Visual Scripting

19 FlowGraph nodes for non-programmer level logic:

| Node | Purpose |
|------|---------|
| `AddScore` | Award points to players/teams |
| `ApplyEffect` | Apply gameplay effects |
| `Branch` | Conditional branching on tag state |
| `Character` | Character actions (heal, damage, teleport) |
| `Counter` | Increment/decrement with threshold |
| `Delay` | Timed delay |
| `EndMatch` / `StartMatch` | Match flow control |
| `Gate` | Open/close/toggle signal flow |
| `GenerateDungeon` | Procedural dungeon generation |
| `Inventory` | Add/remove items |
| `Notification` | Display messages to players |
| `OnZoneEvent` | React to zone enter/exit |
| `PlayCinematic` | Trigger level sequences |
| `Primitive` | Control any primitive by ID |
| `Quest` | Start/advance/complete quests |
| `Random` | Randomized output selection |
| `SpawnActor` | Spawn actors at runtime |
| `TeleportPlayer` | Move players to targets |

---

## Architecture

```
UEWorldsCore (plugin)
├── UEWorldsCore module          ← Infrastructure layer
│   ├── Primitives/              Signal-based interactive objects
│   ├── Creator/                 HTTP API, serialization, undo/redo
│   ├── Taxonomy/                Asset classification
│   ├── Save/                    Persistence
│   └── Interfaces/              IUWDamageable, IUWSaveable, etc.
│
├── UEWorldsGameplay module      ← Gameplay layer
│   ├── Character, Camera        ALS + GAS character
│   ├── Combat, Inventory        Weapons, items
│   ├── GameModes                6 game modes
│   ├── Economy, Quest           Currencies, quests
│   ├── Social                   Chat, trust, moderation
│   ├── Environment              Weather, day/night, hazards
│   ├── Metaverse                Instances, portals, permissions
│   ├── Network                  Teams, sessions, optimization
│   └── Objects/                 16 concrete primitives
│
├── UWFlowNodes module           ← Visual scripting layer
│   └── 19 FlowGraph nodes
│
└── UWCommonUI module            ← UI layer
    └── HUD, scoreboard, widgets
```

### Communication Patterns

Systems communicate through **four abstraction layers**, never via direct cross-system coupling:

1. **Signal System** — Primitives send `FUWSignalPayload` to named connections
2. **GameplayTags** — All state and identity is tag-based (`UW.` prefix)
3. **GAS Events** — Gameplay effects and abilities via Gameplay Ability System
4. **Event Subsystem** — `UUWEventSubsystem` for timed events with participation and rewards

### Extension Model

Level authors create **GameFeature plugins** that depend on UEWorldsCore:

```
GameFeatures/GF_MyLevel/
├── GF_MyLevel.uplugin           → depends on UEWorldsCore
├── Content/
│   ├── Maps/MyLevel.umap
│   └── Blueprints/...
└── Source/GF_MyLevel/           → (optional C++)
    └── MyCustomGameMode.cpp     → subclasses AUWGameModeBase
```

All base classes (game modes, weapons, economy types, quest types) are in Core and designed for subclassing. GameFeatures are the distribution unit for levels and custom content.

---

## Dependencies

| Plugin | Purpose |
|--------|---------|
| GameplayAbilities | Ability System (GAS) |
| ALS | Advanced Locomotion System (character movement) |
| Flow | FlowGraph visual scripting framework |
| CommonUI | Common UI framework |
| OUUTags | GameplayTag utilities |
| OpenUnrealUtilities | General UE utilities |
| ProceduralDungeon | Dungeon generation algorithms |
| SignificanceManager | LOD/tick significance |
| ModularGameplay | Modular gameplay framework |
| GameFeatures | GameFeature plugin support |
| OnlineSubsystem | Online services |
| OnlineSubsystemUtils | Online service utilities |

---

## Quick Start

### 1. Enable the Plugin

Add to your `.uproject`:
```json
{
    "Name": "UEWorldsCore",
    "Enabled": true
}
```

### 2. Add Module Dependencies

In your module's `Build.cs`:
```csharp
PublicDependencyModuleNames.AddRange(new string[]
{
    "UEWorldsCore",       // Primitives, subsystems, serialization
    "UEWorldsGameplay"    // Character, combat, economy, quests
});
```

### 3. Access Core Systems

```cpp
#include "Core/UWSubsystem.h"

// Get the central subsystem
UUWSubsystem* UWSub = UUWSubsystem::Get(this);

// Find primitives by tag
TArray<AUWPrimitive*> Doors = UWSub->GetPrimitivesByTag(
    FGameplayTag::RequestGameplayTag("UW.Object.Door"));

// Send a signal
FUWSignalPayload Signal;
Signal.SourceTag = FGameplayTag::RequestGameplayTag("UW.Object.Switch");
Signal.bActivate = true;
MySwitch->SendSignal(Signal);
```

### 4. Create a Custom Primitive

```cpp
#include "Primitives/UWPrimitive.h"

UCLASS(Blueprintable)
class AMyTrap : public AUWPrimitive
{
    GENERATED_BODY()

protected:
    virtual void OnSignalReceived(const FUWSignalPayload& Signal) override
    {
        if (Signal.bActivate)
        {
            // Custom trap logic
        }
    }
};
```

### 5. Create a GameFeature

Level authors extend Core by creating GameFeature plugins:

```cpp
// In your GameFeature's Build.cs
PublicDependencyModuleNames.Add("UEWorldsCore");
PublicDependencyModuleNames.Add("UEWorldsGameplay");

// Subclass any Core class
UCLASS()
class AMyRacingMode : public AUWRaceGameMode { ... };
```

---

## GameplayTag Taxonomy

All tags use the `UW.` prefix with PascalCase segments (3–4 levels deep, max 5):

| Domain | Examples | Count |
|--------|----------|-------|
| `UW.Character.*` | `State.Alive`, `State.Dead`, `Action.Jump` | 12 |
| `UW.Primitive.*` | `State.Active`, `State.Locked`, `Trigger.OnEnter` | 8 |
| `UW.Score.*` | `Kill`, `Assist`, `Objective`, `FlagCapture` | 10 |
| `UW.Equipment.*` | `Slot.Primary`, `Slot.Secondary`, `Slot.Melee` | 6 |
| `UW.Damage.*` | `Type.Bullet`, `Type.Melee`, `Type.Explosive` | 8 |
| `UW.Modifier.*` | `Speed`, `Damage`, `Health`, `Shield` | 6 |
| `UW.Team.*` | `Red`, `Blue`, `Neutral`, `Spectator` | 4 |
| `UW.Taxonomy.*` | Full asset taxonomy (~2900 tags) | ~2900 |

Tags are declared as `extern FNativeGameplayTag` in `namespace UWTags` — see `UWGameplayTags.h` and `UWTaxonomyTags.h`.

---

## Supported Versions

| Plugin Version | Unreal Engine | Status |
|---------------|---------------|--------|
| 0.4.0 | 5.7 | Current (Beta) |

---

## Project

UEWorldsCore is developed by the NALWorlds Team as the open-source foundation of the [NALWorlds](https://nal.digital) platform.

- **Repository**: GitLab.nal.digital
- **Issues**: GitLab Issues
- **License**: See LICENSE file
