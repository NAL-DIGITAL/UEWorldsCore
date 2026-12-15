# UEWorldsCore

> **Tag-based, text-native (`*.uworld.json`) universal world simulator & gameplay SDK for Unreal Engine 5.9**

[![Unreal Engine](https://img.shields.io/badge/Unreal_Engine-5.9-0E1128?logo=unrealengine)](https://www.unrealengine.com/)
[![Version](https://img.shields.io/badge/version-0.5.0--ue5.9-blue)](https://github.com/NAL-DIGITAL/UEWorldsCore/releases)
[![Modules](https://img.shields.io/badge/modules-27_(25_runtime_+_MCP_+_tests)-informational)](#architecture--modules)
[![Tests](https://img.shields.io/badge/headless_tests-1,597%2F1,597_passing-brightgreen)](Docs/TESTING.md)
[![Shipping](https://img.shields.io/badge/Win64_Shipping-verified-brightgreen)](#building--testing)
[![License](https://img.shields.io/badge/license-Apache_2.0_+_Commons_Clause-orange)](LICENSE)

**UEWorldsCore** is the open-core gameplay and world-building SDK behind **NALWorlds**. Built in C++20 for **Unreal Engine 5.9**, it pairs a **3-axis GameplayTag ontology (~2,933 tags)**, **Worlds-as-Text (`*.uworld.json`) serialization**, a **native UE 5.9 MCP Toolset (`UWCreatorToolset`)**, and a **hardened Lua scripting sandbox (`uw.*`)** with 25 modular runtime systems covering characters, GAS combat, inventory, economy, quests, AI/Mass crowds, destruction, ecology, and deterministic headless simulation.

---

## Why UEWorldsCore?

| Capability | What You Get Out of the Box |
|---|---|
| **Worlds-as-Text (`*.uworld.json`)** | Human-readable, Git-diffable, LLM-native world documents (`SchemaVersion = 2`) with stable logical aliases (`uw:door`, `uw:switch`, …), nested `documentRef` composition with cycle protection, and a **World Style Bible** for style-locked AI generation. See [WORLD_TEXT.md](Docs/WORLD_TEXT.md). |
| **Native UE 5.9 MCP Toolset** | `UWCreatorToolset` (`UToolsetDefinition`, auto-registered via `UToolsetRegistry`) exposes `ListWorldDocuments`, `ValidateWorldDocument`, `ResolvePrimitiveAlias`, `ListPrimitiveAliases`, `QueryTaxonomyTags`, `InspectEditorWorldSignals`, and `ExportEditorWorldToJson` directly over UE 5.9's built-in `ModelContextProtocol` (`http://127.0.0.1:8000/mcp`). |
| **Hardened Lua Sandbox (`uw.*`)** | `UUWLuaState` (34+ `uw.*` functions + extensible plugin registry `IUWLuaExtension`) with preemptive bytecode instruction quotas (`LUA_MASKCOUNT`), memory caps, spawn rate-limiting, reflection allowlists, and deterministic replay PRNG (`uw.seed` / `uw.random`). See [LUA_API.md](Docs/LUA_API.md). |
| **3-Axis Tag Ontology (~2,933 tags)** | Every object is classified along **Taxonomy** (what it IS), **Property** (what it HAS), and **Affordance** (what it CAN DO). See [TAG_TAXONOMY.md](Docs/TAG_TAXONOMY.md) and [TAG_TAXONOMY_COMPACT.md](Docs/TAG_TAXONOMY_COMPACT.md). |
| **32 Composable Primitives + Signal Bus** | Doors, switches, platforms, pressure plates, logic gates, counters, timers, spawners, destructibles, breachable walls, teleporters, water, campfires (Niagara) wired by `FUWSignalPayload` with max depth + per-chain dispatch budget (`1000`). See [PRIMITIVES.md](Docs/PRIMITIVES.md). |
| **Multiplayer & UE 5.9 Iris Ready** | PushModel dirty-marking + `GetLifetimeReplicatedProps` across primitives, characters, inventory, and game modes, plus a ready-to-use UE 5.9 Iris `FieldOfViewNetObjectPrioritizer` config. See [IRIS_REPLICATION.md](Docs/IRIS_REPLICATION.md). |
| **Battle-Tested Engineering** | Verified on UE 5.9.0 (`BuildSettingsVersion.V8`, `Unreal5_9` include order, Win64 Editor + monolithic Win64 Shipping) with **1,597 passing headless automation tests** and zero UBT circular dependencies. See [TESTING.md](Docs/TESTING.md) and [PERFORMANCE.md](Docs/PERFORMANCE.md). |

---

## Architecture & Modules

`UEWorldsCore` contains **27 C++ modules** (~283K LOC, zero circular dependencies):

| Layer | Modules | Highlights |
|---|---|---|
| **Core & Primitives** | `UEWorldsCore`, `UWObjects`, `UWEnvironment` | `AUWPrimitive`, Signal Bus, `UUWLuaState`, `UUWLuaContextProvider`, Style Bible, actor pooling, aggregate tick, 32 primitives, weather/biomes/seasons/day-night |
| **Worlds-as-Text & AI Tooling** | `UWCreator`, `UWCreatorToolset` *(Editor)*, `UWTaxonomy`, `UWAutoLabel` | `FUWWorldDocument` (`*.uworld.json` + `.uwld`), schema migration & `uw:*` aliases, HTTP API (`:8090`), native UE 5.9 MCP toolset, 6-stage auto-labelling cascade with `IModularFeature` vision seam |
| **Character, Combat & Avatar** | `UWCharacter`, `UWCombat`, `UWAnimation`, `UWAvatar`, `UWAvatarUI` | ALS/ALSXT + GAS character, tiered Shield→Health→Bleed damage, per-limb hits, melee/ranged weapons, NNE animation, VRM avatar customization |
| **RPG, Social & Game Modes** | `UWInventory`, `UWProgression`, `UWSocial`, `UWGameplay`, `UWCommonUI`, `UWFlowNodes` | Equipment/crafting/QuickBar, quests/XP/economy/tech tree/QuestGen, Inkpot dialogue & affinity, 11 game modes + Wave A/B genre modules, CommonUI HUD, 18+ FlowGraph nodes |
| **AI & Emergent Simulation** | `UWAI`, `UWSimulation`, `UWMaterial`, `UWBio`, `UWPsych`, `UWEcoSim`, `UWMacroEconomy`, `UWSimHarness` | MassEntity crowds & formations, RPAI GOAP, BTPP XML behavior trees, material phase transitions, physiology, OCEAN/Plutchik/OCC psychology, Lotka-Volterra ecology, Vic3-style macro economy, headless `DIAG` sim harness |
| **Verification** | `UWTests` *(DeveloperTool)* | Headless unit, world, signal, Lua, serialization, E2E artifact (cross-platform RFC 6234 SHA-256), and simulation coverage tests |

---

## Ecosystem (Other Open-Source Repos in `NAL-DIGITAL`)

Pair `UEWorldsCore` with our sibling open-source plugins and **UE 5.9-compatible third-party forks**:

- **[UWMechanics](https://github.com/NAL-DIGITAL/UWMechanics)** (`Apache 2.0`) — 7 standalone mechanic modules: `UWTargeting` (lock-on), `UWLogicSolver` (randomizer completability), `UWSchedules` (timetables/time loops), `UWPlatformFighter`, `UWPlatformer`, `UWRacing`, `UWProcessor` (programmable assembly VM primitive).
- **[UWInteraction](https://github.com/NAL-DIGITAL/UWInteraction)** (`Apache 2.0`) — Trace-based Instigator/Target interaction components.
- **[UWDevTools](https://github.com/NAL-DIGITAL/UWDevTools)** (`Apache 2.0`) — Dev-only Cog ImGui debug windows (`F1`) + live `NALWorlds.Primitives` signal-wiring inspector.
- **[48 UE 5.9-ported Third-Party / Lyra / Modular / AKKAYA Forks](https://github.com/NAL-DIGITAL)** — `ALS` (UE 5.9 + Shipping), `ALSXT` (no `StructUtils`), `Cog` (Shipping fix), `VoxelPlugin`, `FlowGraph 2.5`, `PCGExtendedToolkit` (5.9), `VibeUE` (5.9), `ProceduralDungeon 3.9.4`, `LGUI`, `Inkpot`, `LuaMachine`, `VRM4U`, `glTFRuntime`, `RealtimeMeshComponent`, `KawaiiPhysics`, `ThermoForge`, Lyra extracted plugins, and more.

---

## Documentation

| Guide | Description |
|---|---|
| [Docs/WORLD_TEXT.md](Docs/WORLD_TEXT.md) | `*.uworld.json` format, `documentRef` nesting, overrides, logical `uw:*` aliases |
| [Docs/TAG_TAXONOMY.md](Docs/TAG_TAXONOMY.md) | Canonical 3-axis tag ontology (~2,933 `UW.*` tags) |
| [Docs/TAG_TAXONOMY_COMPACT.md](Docs/TAG_TAXONOMY_COMPACT.md) | Token-efficient taxonomy reference for LLM / MCP context injection |
| [Docs/LUA_API.md](Docs/LUA_API.md) | Complete `uw.*` Lua scripting reference & sandbox security model |
| [Docs/PRIMITIVES.md](Docs/PRIMITIVES.md) | Reference for all 32 built-in interactive primitives & signal routing |
| [Docs/IRIS_REPLICATION.md](Docs/IRIS_REPLICATION.md) | UE 5.9 Iris + `FieldOfViewNetObjectPrioritizer` multiplayer setup |
| [Docs/DESTRUCTION.md](Docs/DESTRUCTION.md) | Breachable walls & structural collapse systems |
| [Docs/GENRE_MODULES.md](Docs/GENRE_MODULES.md) | Built-in genre systems (RTS formations, BTPP, Match-3, Auto-Battler, Time Rewind, Tech Tree, etc.) |
| [Docs/TESTING.md](Docs/TESTING.md) | Running & writing headless UE 5.9 automation tests |
| [Docs/PERFORMANCE.md](Docs/PERFORMANCE.md) | Measured optimizations & profiling methodology |

---

## Building & Testing (Unreal Engine 5.9)

### Build (Editor & Shipping)
```powershell
# Win64 Editor (Development)
"D:\UE\UE_5.9\Engine\Build\BatchFiles\Build.bat" YourProjectEditor Win64 Development `
  -Project="Path\To\YourProject.uproject" -WaitMutex -NoHotReload -NoUBA

# Win64 Shipping (Monolithic)
"D:\UE\UE_5.9\Engine\Build\BatchFiles\Build.bat" YourProject Win64 Shipping `
  -Project="Path\To\YourProject.uproject" -WaitMutex -NoHotReload -NoUBA
```

### Run Headless Automation Tests
```powershell
"D:\UE\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "Path\To\YourProject.uproject" `
  -unattended -nopause -NullRHI -nosplash -nosound -stdout -FullStdOutLogOutput `
  -ExecCmds="Automation RunTests UEWorlds; Quit" -TestExit="Automation Test Queue Empty"
```

### Enable UE 5.9 Native MCP (`UWCreatorToolset`)
In `Config/DefaultEditorPerProjectUserSettings.ini`:
```ini
[/Script/ModelContextProtocol.ModelContextProtocolSettings]
bAutoStartServer=True
bEnableToolSearch=True
```
Connect any MCP client to `http://127.0.0.1:8000/mcp` to access all `NALWorlds` tools alongside UE 5.9's native Editor Toolsets.

---

## License

Copyright (c) 2024–2026 **Neural Agent Ledger (NAL)**. See [LICENSE](LICENSE) for full terms.
- Free to use in commercial and non-commercial games, mods, research, and education.
- Contributions and pull requests are welcome!
