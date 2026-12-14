# UEWorldsCore — Compact Reference

Tag-based game mechanics plugin for UE 5.8. 25 runtime modules + 1 test module (`UWTests`, DeveloperTool), ~283K LOC of which ~25K is tests, 32 primitives, signal system, 11 game modes + 15 genre modules (2026-05-13). The module list of record is `UEWorldsCore.uplugin`.

## Modules

| Module | Type | Purpose |
|--------|------|---------|
| UEWorldsCore | Runtime | Core: primitives base, signal system, gameplay tags, subsystems |
| UWCreator | Runtime | World serialization (FUWWorldDocument), text worlds + nesting ([`Docs/WORLD_TEXT.md`](Docs/WORLD_TEXT.md)), HTTP API, undo/redo, taxonomy |
| UWTaxonomy | Runtime | Mesh classification, auto-wrapper, tag mapping |
| UWCharacter | Runtime | AUWCharacter (ALS-based), metrics, modifiers, input, interactions |
| UWCombat | Runtime | Damage pipeline, weapons, projectiles, GAS abilities |
| UWInventory | Runtime | Item definitions, equipment slots, inventory management |
| UWProgression | Runtime | Quests, achievements, XP/leveling |
| UWObjects | Runtime | Primitive subclasses (Switch, Door, Platform, Pickup, etc.) |
| UWEnvironment | Runtime | Weather, time-of-day, environmental effects |
| UWGameplay | Runtime | Game modes, scoring, teams, match flow, save system |
| UWAI | Runtime | AI agents, MassEntity integration, RPAI, patrol, smart objects |
| UWSocial | Runtime | Dialogue trees, social features, moderation |
| UWAnimation | Runtime | ML motion capture, NNE integration, anim test actors |
| UWFlowNodes | Runtime | FlowGraph visual scripting (18 nodes) |
| UWCommonUI | Runtime | HUD, scoreboards, widgets (CommonUI + LGUI) |
| UWSimulation | Runtime | Director, scheduler, simulation data tables |
| UWSimHarness | Runtime | Headless simulation harness (DIAG output, used by JankYard + UWLife) |
| UWPsych | Runtime | Personality, emotion, memory - owner of the cognitive axis |
| UWBio | Runtime | Biology/physiology model |
| UWMaterial | Runtime | Material/substance model |
| UWEcoSim | Runtime | Ecology simulation |
| UWMacroEconomy | Runtime | Macro-economic model |
| UWAvatar | Runtime | Avatar definition + customisation |
| UWAvatarUI | Runtime | Avatar editor widgets |
| UWAutoLabel | Runtime | Auto-labelling cascade (6 stages) |
| UWTests | DeveloperTool | Automation tests for all modules above |

### Sub-modules added 2026-05-13 (15 new feature folders, 22.7K LOC)

| Path | Purpose | LOC |
|------|---------|-----|
| UWAI/Crowd/ | RTS unit selection, formations (Line/Wedge/Box/Column), boids forces | 2091 |
| UWAI/BTPP/ | Behavior Tree++ — XML-authored reactive trees, Groot-style, 9 node types | 2816 |
| UWProgression/Incremental/ | Idle/clicker: BigNumber (mantissa/exponent), generators, prestige system | 2151 |
| UWProgression/QuestGen/ | Tracery grammar quest generator — 5 baked motifs (Kill/Gather/Deliver/Escort/Investigate) | 2324 |
| UWProgression/TechTree/ | Research/unlock DAG with prereqs, Kahn topological sort, completion tracking | 1430 |
| UWGameplay/VehicleAdvanced/ | Pacejka tire physics, engine RPM, auto-shift transmission, drift (5 presets: Sport/Drift/Offroad/Truck/Hypercar) | 2020 |
| UWGameplay/Puzzles/MatchThree/ | Match-3 board (8x8), cascades, combo multipliers, specials | 993 |
| UWGameplay/Puzzles/Stacking/ | Tetris-like grid (10x20), 7-bag piece randomization, SRS rotation system | 1067 |
| UWGameplay/AutoBattler/ | TFT-style autochess, 10Hz fixed-step combat simulator, synergy system, economy shop | 1692 |
| UWGameplay/Asymmetric/ | Asymmetric multiplayer base classes (HunterVsSurvivors, AsymmetricCoop) | 897 |
| UWGameplay/FogOfWar/ | Per-team R8 texture visibility, Unexplored/Explored/Visible levels | 750 |
| UWGameplay/TimeRewind/ | Ring buffer snapshots, radius-based rewind + world freeze mechanics | 1500 |
| UWGameplay/Flight/ | 6DoF flight physics (Atmospheric/Space/Hover modes), autopilot assistant | 1287 |
| UWSocial/Affinity/ | Per-player NPC relationship meter, 5 brackets (Stranger→Friend→Ally→Trusted→Lover) | 865 |
| UWInventory/Cooking/ | Recipe-based cooking stations, ingredient heat tags, completion tracking | 850 |

## Primitives Quick Reference

All primitives inherit `AUWPrimitive`. ClassPath format: `/Script/UEWorldsGameplay.UW<Name>`

### Interaction

| Primitive | Key Properties | Signal Behavior |
|-----------|---------------|-----------------|
| **UWSwitch** | SwitchType(Toggle/Momentary/OneShot), Cooldown(0.5) | IN: any→Toggle OUT: OnSwitched |
| **UWDoor** | DoorType(Swing/Slide/Double), bLocked, RequiredKeyID, OpenTime(1.0), bAutoClose(true), OpenDuration(3.0) | IN: any→Open/Close/Toggle OUT: OnDoorStateChanged |
| **UWPressurePlate** | RequiredWeight(1.0), ActivationDelay(0.0), RequiredActorClass | IN: auto (overlap weight) OUT: OnPressed/OnReleased |
| **UWSequenceLock** | Sequence requirement for puzzle locks | IN: sequence input OUT: OnUnlocked |

### Movement & Transport

| Primitive | Key Properties | Signal Behavior |
|-----------|---------------|-----------------|
| **UWPlatform** | MovementMode(Loop/PingPong/OneShot/Triggered/Spline), MoveSpeed(200), Waypoints[], bCarryPassengers(true) | IN: any→Start/Stop OUT: OnWaypointReached |
| **UWFallingPlatform** | FallDelay(1.0), FallSpeed(800), bResetAfterFall(true), ResetDelay(3.0) | IN: any→trigger fall OUT: OnPlatformFell/OnPlatformReset |
| **UWTeleporter** | LinkedTeleporter, TeleportMode(Instant/Fade/Portal), Cooldown(1.0), bTeleportOnOverlap(true), RequiredTags | IN: any→teleport OUT: OnPreTeleport/OnPostTeleport |
| **UWBouncePad** | LaunchVelocity(0,0,1500), bOverrideVelocity(false), CooldownTime(0.2) | OUT: OnActorLaunched |
| **UWConveyorBelt** | Moves actors across surface | Continuous movement |
| **UWMovableBlock** | Physics-based pushable block | Physics-driven |

### Spawn & Collection

| Primitive | Key Properties | Signal Behavior |
|-----------|---------------|-----------------|
| **UWSpawner** | SpawnMode(Once/Continuous/Wave/Triggered/Respawn), SpawnEntries[], MaxAlive(10), WaveDelay(10), ActorsPerWave(5) | IN: any→SpawnOne/StartSpawning OUT: OnActorSpawned/OnWaveStarted |
| **UWPickup** | PickupType(Consumable/Key/Collectible/Equipment/Quest), ItemID, Amount(1), bRespawns(true), RespawnTime(10), MetricKey | OUT: OnPickupCollected |
| **UWCheckpoint** | Race checkpoint tracking | OUT: OnCheckpointReached |
| **UWGoalVolume** | Destination/win condition zone | OUT: OnGoalReached |

### Logic & Control

| Primitive | Key Properties | Signal Behavior |
|-----------|---------------|-----------------|
| **UWLogicGate** | GateType(AND/OR/NOT/XOR/NAND/NOR), InputPrimitives[] | IN: updates input states OUT: OnOutputChanged |
| **UWCounter** | TargetCount(5), bResetOnTarget(false), bCountDown(false), Min(0), Max(999) | IN: any→Increment OUT: OnCountChanged/OnTargetReached |
| **UWGameTimer** | TimerMode(Countdown/Repeating/Stopwatch), Duration(30), bAutoStart(false), TickInterval(1.0) | IN: any→Start/Stop/Pause OUT: OnTimerFired |

### Damage & Environmental

| Primitive | Key Properties | Signal Behavior |
|-----------|---------------|-----------------|
| **UWLaserEmitter** | BeamDirection, MaxBeamLength(5000), BeamColor(Red), DamagePerSecond(0), BeamWidth(2.0) | IN: any→SetEmitterActive OUT: OnBeamHit/OnBeamBlocked |
| **UWLaserMirror** | Reflects laser beams | Passive reflection |
| **UWDestructibleObject** | Damageable, destroys on threshold (health-based swap-mesh) | OUT: OnDestroyed |
| **UWBreachableWall** | Shoot to cut a WALKABLE hole (Geometry Script boolean); rebuilds render+collision+navmesh | OUT: OnBreached → "Breached" |
| **UWCollapsibleStructure** | Chaos building collapse; support's "Destroyed"/"Breached" signal → RemoveAnchors+strain | IN: "Destroyed"/"Breached" OUT: "Collapsed" |
| **UWEffectVolume** | Damage/effect area | Continuous effect |
| **UWWater** | Water physics volume | Physics-driven |
| **UWZone** | Generic trigger volume (used by KotH) | IN/OUT: OnActorEnter/OnActorExit |

> **Destruction:** full architecture (3-axis taxonomy, walkable-hole boolean, Chaos collapse,
> networking model, setup checklists, 7/7 tests) in [`docs/DESTRUCTION.md`](docs/DESTRUCTION.md).

### Special Purpose

| Primitive | Purpose |
|-----------|---------|
| **UWDanceFloor** | Rhythm mechanics platform |
| **UWPhotoSpot** | Photo mode landmark |
| **UWSeatableObject** | Seating interaction |
| **UWSwingPoint** | Swing mechanic |
| **UWCinematicTrigger** | Triggers cinematic sequences |
| **UWBall** | Physics ball for puzzles/sports |
| **UWTDLane** | Tower defense lane |
| **UWTowerBase** | Tower defense tower placement |
| **UWPatrolPath** | AI patrol waypoint system |

### Genre Boards & Specialized Primitives (2026-05-13)

| Primitive | Module | Purpose | Signal IN | Signal OUT |
|-----------|--------|---------|-----------|------------|
| **UWMatchThreeBoardPrimitive** | UWGameplay/Puzzles/MatchThree | 8x8 match-3 board, cascades, combos | "Swap" (CustomFloats X1/Y1/X2/Y2) | "OnMatch", "OnCascade", "OnGameOver" |
| **UWStackingGridPrimitive** | UWGameplay/Puzzles/Stacking | Tetris-like 10x20 grid, piece preview, hold queue | "MoveLeft/MoveRight/Rotate/Drop/Hold" (any) | "OnLineCleared", "OnGameOver" |
| **UWAutoBattlerBoardPrimitive** | UWGameplay/AutoBattler | 8x8 autochess board, unit placement, synergy calc | "PhaseChanged" (CustomStrings.PhaseName) | "OnUnitPlaced", "OnBattleResult" |
| **UWTimeRewindPrimitive** | UWGameplay/TimeRewind | Triggers radius rewind, world freezes time | "Trigger", "Stop", "Arm", "Disarm" | "OnRewindStarted", "OnRewindEnded", "OnTimeResumed" |
| **UWCookingStationPrimitive** | UWInventory/Cooking | Recipe-based cooking, ingredient validation | "Insert" (CustomStrings.ItemID) | "OnCooked", "OnBurned", "OnRecipeUnlocked" |
| **UWFlightPawnBase** | UWGameplay/Flight | Player-controlled 6DoF flight pawn | Network replicated | Custom cosmetic signals |
| **UWTechTreePrimitive** | UWProgression/TechTree | Grants research nodes on interaction | "UnlockResearch" (CustomStrings.ResearchID) | "OnResearchCompleted", "OnPrereqMet" |

## Signal System

Primitives communicate via `FUWSignalPayload`:
```
SignalName: FName        — "Activated", "Deactivated", "Triggered", etc.
Value: float             — numeric data (counter value, weight, etc.)
bBoolValue: bool         — on/off state
Location: FVector        — spatial context
RelatedActor: AActor*    — who triggered it
Tags: FGameplayTagContainer
CustomFloats/CustomStrings: TMap<FName, ...>
```

**Wiring**: Primitives have `ConnectedPrimitives: TArray<TSoftObjectPtr<AUWPrimitive>>`. Call `SendSignal()` → broadcasts to all connected. Max depth: 64.

**Common Wiring Patterns**:
- `Switch → Door` — flip switch, door opens
- `PressurePlate → Platform` — stand on plate, platform moves
- `Counter(target=3) ← Pickup(×3)` — collect all, counter fires OnTargetReached
- `LogicGate(AND) ← [Switch1, Switch2] → Door` — both switches required
- `Timer(30s) → Spawner` — wave spawning every 30s
- `LaserEmitter → LaserMirror → LaserMirror → PressurePlate` — beam puzzle
- `SequenceLock ← [Switch1, Switch2, Switch3]` — correct order unlocks

## MCP Workflow — Two Servers, Two Worlds

| MCP | Port | Context | Actors persist? | Use for |
|-----|------|---------|----------------|---------|
| **unreal-genai** | 9877 | Editor | Yes (save .umap) | Building levels, spawning geometry & primitives |
| **ue-bridge** | 8090 | PIE only | No (lost on Stop) | Testing gameplay, signals, game state, observer |

**Correct workflow**: Build via GenAI → Save level → Test via ue-bridge in PIE.

GenAI spawns UW primitives with full class paths:
```
actor_class: "/Script/UWObjects.UWSwitch"
actor_class: "/Script/UWObjects.UWDoor"
actor_class: "/Script/UWObjects.UWPickup"
actor_class: "/Script/UWObjects.UWPressurePlate"
```

## HTTP API (UWEditorHttpServer, port 8090)

**Requires PIE** — the server is a `UGameInstanceSubsystem`, starts only when GameInstance exists (Play in Editor or standalone). CVar: `uw.EditorHttpPort` (default 8090, set 0 to disable).

### World & Actors
```
GET  /api/world              → FUWWorldDocument JSON
POST /api/world              → Replace world from JSON
GET  /api/schema             → All spawnable classes + properties
GET  /api/catalog            → Brief class list
POST /api/actors             → Spawn actor (body: FUWActorRecord)
GET  /api/actors/{id}        → Actor details
PATCH /api/actors/{id}       → Update transform/properties
DELETE /api/actors/{id}      → Delete actor
POST /api/connect            → Connect two primitives (sourceId, targetId)
POST /api/batch              → Batch commands
POST /api/undo / /api/redo   → History navigation
```

### Working curl Examples

**CRITICAL**: `location` and `rotation` must be **objects** `{"x":..,"y":..,"z":..}`, NOT arrays `[x,y,z]`. Arrays are silently ignored and actor spawns at origin.

**Spawn actor:**
```bash
curl -s -X POST http://localhost:8090/api/actors \
  -H "Content-Type: application/json" \
  -d '{"classPath":"/Script/UWObjects.UWSwitch","location":{"x":300,"y":0,"z":50},"properties":{"SwitchType":{"type":"string","value":"Toggle"}}}'
# Response: {"success":true,"actorId":"Actor_0"}
```

**Spawn door (if JSON has nested quotes, use file):**
```bash
echo '{"classPath":"/Script/UWObjects.UWDoor","location":{"x":600,"y":0,"z":50}}' > /tmp/door.json
curl -s -X POST http://localhost:8090/api/actors -H "Content-Type: application/json" -d @/tmp/door.json
```

**Connect signals (camelCase keys!):**
```bash
curl -s -X POST http://localhost:8090/api/connect \
  -H "Content-Type: application/json" \
  -d '{"sourceId":"Actor_0","targetId":"Actor_1"}'
# NOT source_id/target_id — use sourceId/targetId
```

**Batch spawn:**
```bash
curl -s -X POST http://localhost:8090/api/batch -H "Content-Type: application/json" -d '{
  "commands": [
    {"action":"spawn","classPath":"/Script/UWObjects.UWPickup","location":{"x":100,"y":0,"z":50}},
    {"action":"spawn","classPath":"/Script/UWObjects.UWCounter","location":{"x":200,"y":0,"z":50}}
  ]
}'
# classPath goes directly in command object, NOT in a "data" sub-object
```

### Common Pitfalls
- **location/rotation format**: `{"x":0,"y":0,"z":0}` — object, not array
- **connect keys**: `sourceId`/`targetId` (camelCase), not `source_id`/`target_id`
- **batch format**: fields go in command object directly, not in nested `data`
- **properties format**: `{"PropName":{"type":"string","value":"Toggle"}}` — each property is `{type, value}`
- **PIE required**: HTTP server only runs during Play-in-Editor, not in editor alone
- **bash quoting**: complex JSON with nested quotes may fail in bash — use `curl -d @file.json`

### Taxonomy
```
GET  /api/taxonomy/classify  → Mesh → tags + recommended class
POST /api/taxonomy/wrap      → Auto-wrap mesh into tagged actor
GET  /api/taxonomy/rules     → List rules
GET  /api/taxonomy/mappings  → Tag → property mappings
```

### Game State
```
GET  /api/game/state         → time, FPS, players, match state, map
GET  /api/game/mode          → Current mode config
POST /api/game/set-mode      → Change mode (next map load)
GET  /api/game/scores        → Player/team scores
GET  /api/game/quests        → Active quests + progress
```

### Player & Observer
```
GET  /api/player/status       → location, health, state
POST /api/player/move-to      → NavMesh movement (polls until arrival)
POST /api/player/look-at      → Camera direction
POST /api/player/interact     → Interact with actor
POST /api/player/use-ability  → Activate by tag
POST /api/player/attack       → Attack target

POST /api/observer/spawn      → Free-flying spectator
POST /api/observer/move-to    → Fly to location
GET  /api/observer/screenshot → Base64 PNG capture
GET  /api/observer/status     → Position, rotation
DELETE /api/observer          → Destroy
```

## Game Modes

| Mode | ClassPath | Required Actors | Key Config |
|------|-----------|-----------------|------------|
| **Deathmatch** | UWDeathmatchGameMode | SpawnPoints | ScoreLimit, TimeLimit |
| **CTF** | UWCaptureTheFlagGameMode | 2× FlagSpawn, 2× FlagBase | NumTeams(2), CaptureLimit |
| **KotH** | UWKingOfTheHillGameMode | UWZone (hill) | ScoreLimitToWin(250), PointsPerSecond(1), CaptureSpeed |
| **Elimination** | UWEliminationGameMode | SpawnPoints | RoundsToWin(5), LivesPerRound(1), RoundTimeLimit(120) |
| **Race** | UWRaceGameMode | UWCheckpoint[], FinishTrigger | LapCount, CountdownTime |
| **BattleRoyale** | UWBattleRoyaleGameMode | SafeZone, SpawnPoints | ShrinkInterval, DamageOutside |
| **Survival** | UWSurvivalGameMode | UWSpawner[] | WaveCount, Difficulty scaling |
| **TowerDefense** | UWTowerDefenseGameMode | UWTDLane[], UWTowerBase[] | Gold, WaveConfig |

## World Document Format (FUWWorldDocument)

```json
{
  "metadata": {
    "worldName": "My Level",
    "author": "...",
    "formatVersion": 1,
    "gameModeClass": "/Script/UEWorldsGameplay.UWDeathmatchGameMode"
  },
  "actors": [
    {
      "actorID": "Switch_1",
      "classPath": "/Script/UEWorldsGameplay.UWSwitch",
      "location": [100, 200, 0],
      "rotation": [0, 90, 0],
      "scale": [1, 1, 1],
      "properties": {
        "SwitchType": {"type": "string", "value": "Toggle"}
      },
      "tags": ["UW.State.Primitive.Active"]
    }
  ],
  "connections": [
    {"sourceActorID": "Switch_1", "targetActorID": "Door_1", "signalName": "Activated"}
  ]
}
```

## Worlds as Text (`.uworld.json`)

The binary path (`UUWWorldSerializer`, UWLD v2) ships a world down a wire; the text path
(`UWWorldText`) is the one a person or an agent edits. `Content/Worlds/<name>.uworld.json`, sorted
keys, empty fields dropped, LF — the same document is the same bytes every time.

A record with `documentRef` is a whole document standing at that transform: `FUWDocumentComposer`
expands it, prefixing every ID inside with `<instanceId>/`, remapping connections and parent links,
and applying `overrides` keyed `InnerActorId.PropertyName`. Cycles are refused, depth is capped at
16, and one broken reference costs one missing thing rather than the whole level.

`Content/Worlds/room.uworld.json` + `house.uworld.json` are a working example, checked by a test.
`Content/Python/uw_worlds.py` lists, searches and validates documents with no engine at all.

Full reference: [`Docs/WORLD_TEXT.md`](Docs/WORLD_TEXT.md).

## Conventions

- All tags: `UW.Domain.Subdomain.Leaf` (PascalCase, 3-5 segments)
- Declared as `extern UEWORLDSCORE_API FNativeGameplayTag` in `namespace UWTags`
- Three-axis classification: Taxonomy (what IS) / Property (what HAS) / Affordance (what CAN DO)
- Full tag reference: `docs/TAG_TAXONOMY_COMPACT.md` (~2933 tags)
