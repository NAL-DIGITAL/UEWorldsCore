# Lua Scripting API Reference

NALWorlds Lua runtime (`UUWLuaState`) provides 35+ functions in the global `uw` table for world manipulation, queries, and game state management.

## Setup & Execution

### Create a Lua State

In C++:

```cpp
UUWLuaState* LuaState = NewObject<UUWLuaState>();
FString ErrorMsg;
bool bSuccess = LuaState->ExecuteLuaString(
    TEXT("local id = uw.spawn('/Script/UWObjects.UWSwitch', 100, 0, 50)"),
    ErrorMsg
);
if (!bSuccess) {
    UE_LOG(LogTemp, Error, TEXT("Lua error: %s"), *ErrorMsg);
}
```

In Blueprint:

1. Get reference to `UWLuaState` object
2. Call **Execute Lua String** node
3. Input Lua code, bind to **OnExecutionResult** event

### Security Settings

```cpp
LuaState->bAllowIO = false;           // No file read/write
LuaState->bAllowOS = false;           // No system command execution
LuaState->MaxExecutionTime = 5.0f;    // Kill runaway scripts after 5s
```

## Function Reference

### World Manipulation

#### `uw.spawn(classPath, x, y, z) → actor_id`

Spawn an actor at world location.

**Parameters:**
- `classPath` (string) — Full UE class path, e.g. `/Script/UWObjects.UWSwitch`
- `x`, `y`, `z` (number) — World position

**Returns:** Actor ID (string) for use in other functions

**Example:**
```lua
local switch_id = uw.spawn("/Script/UWObjects.UWSwitch", 100, 0, 50)
local door_id = uw.spawn("/Script/UWObjects.UWDoor", 300, 0, 50)
```

#### `uw.destroy(actor_id) → bool`

Delete an actor from the world.

**Parameters:**
- `actor_id` (string) — Target actor ID

**Returns:** true if destroyed, false if not found

**Example:**
```lua
local success = uw.destroy("Switch_1")
if success then
    uw.log("Switch deleted")
end
```

#### `uw.move(actor_id, x, y, z) → bool`

Teleport actor to new location (instant).

**Parameters:**
- `actor_id` (string) — Target actor ID
- `x`, `y`, `z` (number) — New world position

**Returns:** true if moved, false if actor not found

**Example:**
```lua
uw.move("Door_1", 500, 100, 50)
```

#### `uw.rotate(actor_id, pitch, yaw, roll) → bool`

Set actor rotation (in degrees).

**Parameters:**
- `actor_id` (string) — Target actor ID
- `pitch`, `yaw`, `roll` (number) — Rotation in degrees (0-360)

**Returns:** true if rotated, false if not found

**Example:**
```lua
uw.rotate("Door_1", 0, 90, 0)  -- Rotate 90 degrees around Z axis
```

#### `uw.scale(actor_id, x, y, z) → bool`

Set actor scale.

**Parameters:**
- `actor_id` (string) — Target actor ID
- `x`, `y`, `z` (number) — Scale factors (1.0 = normal size)

**Returns:** true if scaled, false if not found

**Example:**
```lua
uw.scale("Platform_1", 2.0, 2.0, 1.0)  -- Double width and depth
```

#### `uw.set_property(actor_id, prop_name, value) → bool`

Set a reflected property on an actor.

**Parameters:**
- `actor_id` (string) — Target actor ID
- `prop_name` (string) — Property name (e.g. "SwitchType", "Cooldown")
- `value` (any) — New value (type must match property)

**Returns:** true if set, false if property not found or type mismatch

**Example:**
```lua
uw.set_property("Switch_1", "SwitchType", "Toggle")
uw.set_property("Door_1", "Cooldown", 2.5)
uw.set_property("Counter_1", "TargetCount", 5)
```

#### `uw.get_property(actor_id, prop_name) → value`

Get a reflected property from an actor.

**Parameters:**
- `actor_id` (string) — Target actor ID
- `prop_name` (string) — Property name

**Returns:** Property value (Lua type), or nil if not found

**Example:**
```lua
local switch_type = uw.get_property("Switch_1", "SwitchType")
local door_state = uw.get_property("Door_1", "CurrentState")
uw.log("Switch type: " .. tostring(switch_type))
```

### Signal System

#### `uw.connect(source_id, target_id) → bool`

Connect source primitive to target (signal routing).

**Parameters:**
- `source_id` (string) — Source actor ID
- `target_id` (string) — Target actor ID

**Returns:** true if connected, false if either actor not found

**Example:**
```lua
uw.connect("Switch_1", "Door_1")
uw.connect("PressurePlate_1", "Platform_1")
```

#### `uw.disconnect(source_id, target_id) → bool`

Disconnect signal routing between two primitives.

**Parameters:**
- `source_id` (string) — Source actor ID
- `target_id` (string) — Target actor ID

**Returns:** true if disconnected, false if connection doesn't exist

**Example:**
```lua
uw.disconnect("Switch_1", "Door_1")
```

#### `uw.signal(actor_id, signal_name, [value]) → bool`

Send a signal to an actor (fires all connected receivers).

**Parameters:**
- `actor_id` (string) — Target actor ID
- `signal_name` (string) — Signal name (e.g. "Activated", "Deactivated")
- `value` (number, optional) — Numeric payload (default 0)

**Returns:** true if sent, false if actor not found

**Example:**
```lua
uw.signal("Switch_1", "Activated", 100)
uw.signal("Counter_1", "Increment")
```

### Scene Queries

#### `uw.get_actors([class_filter]) → {actor_id, ...}`

Get all actors in the world, optionally filtered by class.

**Parameters:**
- `class_filter` (string, optional) — Class name pattern (e.g. "UWSwitch")

**Returns:** Array of actor IDs

**Example:**
```lua
local all_actors = uw.get_actors()
uw.log("Total actors: " .. #all_actors)

local all_switches = uw.get_actors("UWSwitch")
for _, switch_id in ipairs(all_switches) do
    uw.log("Found switch: " .. switch_id)
end
```

#### `uw.get_actors_in_radius(x, y, z, radius, [class_filter]) → {actor_id, ...}`

Get actors within a sphere radius.

**Parameters:**
- `x`, `y`, `z` (number) — Center location
- `radius` (number) — Search radius in cm
- `class_filter` (string, optional) — Class name pattern

**Returns:** Array of actor IDs

**Example:**
```lua
local nearby = uw.get_actors_in_radius(0, 0, 50, 500, "UWPickup")
uw.log("Pickups nearby: " .. #nearby)
```

#### `uw.find_actor(actor_id) → actor_id or nil`

Check if actor exists and get its ID.

**Parameters:**
- `actor_id` (string) — Actor ID to verify

**Returns:** The actor ID if found, nil if not found

**Example:**
```lua
if uw.find_actor("Door_1") then
    uw.log("Door exists")
else
    uw.log("Door not found, spawning...")
    uw.spawn("/Script/UWObjects.UWDoor", 0, 0, 0)
end
```

#### `uw.get_actor_class(actor_id) → class_path`

Get the full UE class path of an actor.

**Parameters:**
- `actor_id` (string) — Target actor ID

**Returns:** Class path string (e.g. "/Script/UWObjects.UWSwitch"), or nil if not found

**Example:**
```lua
local class = uw.get_actor_class("Actor_0")
uw.log("Actor class: " .. tostring(class))
```

#### `uw.get_location(actor_id) → {x, y, z}`

Get actor world position.

**Parameters:**
- `actor_id` (string) — Target actor ID

**Returns:** Array [x, y, z], or nil if not found

**Example:**
```lua
local loc = uw.get_location("Door_1")
if loc then
    uw.log(string.format("Door at: %.0f, %.0f, %.0f", loc[1], loc[2], loc[3]))
end
```

#### `uw.get_rotation(actor_id) → {pitch, yaw, roll}`

Get actor rotation.

**Parameters:**
- `actor_id` (string) — Target actor ID

**Returns:** Array [pitch, yaw, roll] in degrees, or nil if not found

**Example:**
```lua
local rot = uw.get_rotation("Door_1")
if rot then
    uw.log(string.format("Rotation: pitch=%.0f yaw=%.0f roll=%.0f", rot[1], rot[2], rot[3]))
end
```

### Game State

#### `uw.get_player_count() → number`

Get current player count in match.

**Returns:** Number of connected players

**Example:**
```lua
local count = uw.get_player_count()
if count < 2 then
    uw.log("Waiting for players...")
end
```

#### `uw.get_variable(var_name) → value`

Get a game variable (stored in world state).

**Parameters:**
- `var_name` (string) — Variable name

**Returns:** Variable value (any Lua type), or nil if not found

**Example:**
```lua
local difficulty = uw.get_variable("GameDifficulty")
local wave_number = uw.get_variable("CurrentWave")
```

#### `uw.set_variable(var_name, value) → bool`

Set a game variable.

**Parameters:**
- `var_name` (string) — Variable name
- `value` (any) — Value to store

**Returns:** true always (creates variable if not exists)

**Example:**
```lua
uw.set_variable("GameDifficulty", "Hard")
uw.set_variable("CurrentWave", 5)
uw.set_variable("BossHealth", 100)
```

#### `uw.get_time() → float`

Get current match time in seconds (from start of match).

**Returns:** Elapsed time

**Example:**
```lua
local t = uw.get_time()
if t > 300 then
    uw.log("5 minutes have passed")
end
```

#### `uw.set_game_mode(mode_class) → bool`

Set the game mode (takes effect on next map load).

**Parameters:**
- `mode_class` (string) — Full mode class path, e.g. `/Script/UWGameplay.UWDeathmatchGameMode`

**Returns:** true if set, false on error

**Example:**
```lua
uw.set_game_mode("/Script/UWGameplay.UWCaptureTheFlagGameMode")
```

### Context & Camera

#### `uw.get_camera_location() → {x, y, z}`

Get the editor/observer camera position.

**Returns:** Array [x, y, z]

**Example:**
```lua
local cam = uw.get_camera_location()
uw.log(string.format("Camera at: %.0f, %.0f, %.0f", cam[1], cam[2], cam[3]))
```

#### `uw.get_camera_rotation() → {pitch, yaw, roll}`

Get the editor/observer camera rotation.

**Returns:** Array [pitch, yaw, roll] in degrees

**Example:**
```lua
local rot = uw.get_camera_rotation()
uw.log(string.format("Camera looking: yaw=%.0f", rot[2]))
```

### Undo/Redo

#### `uw.undo() → bool`

Undo last command (if undo history exists).

**Returns:** true if undo performed, false if history empty

**Example:**
```lua
uw.undo()
uw.log("Last action undone")
```

#### `uw.redo() → bool`

Redo last undone command.

**Returns:** true if redo performed, false if redo history empty

**Example:**
```lua
uw.redo()
uw.log("Last action redone")
```

### Progress Reporting

#### `uw.progress(message) → bool`

Send progress message to AI Editor UI (streaming updates).

**Parameters:**
- `message` (string) — Status message

**Returns:** true always

**Example:**
```lua
uw.progress("Spawning level geometry...")
local start = uw.get_time()

for i = 1, 100 do
    uw.spawn("/Script/UWObjects.UWPickup", i * 100, 0, 50)
    if i % 10 == 0 then
        uw.progress(string.format("Spawned %d pickups...", i))
    end
end

uw.progress("Level setup complete!")
```

### Asset Discovery

#### `uw.get_spawnable_classes() → {class_path, ...}`

List all spawnable actor classes in the game.

**Returns:** Array of full class paths

**Example:**
```lua
local classes = uw.get_spawnable_classes()
uw.log("Available classes: " .. #classes)
for _, class in ipairs(classes) do
    if string.find(class, "UWSwitch") then
        uw.log("Found: " .. class)
    end
end
```

#### `uw.get_class_properties(class_path) → {prop_name, ...}`

Get list of settable properties for a class.

**Parameters:**
- `class_path` (string) — Full class path

**Returns:** Array of property names

**Example:**
```lua
local props = uw.get_class_properties("/Script/UWObjects.UWSwitch")
uw.log("Switch properties:")
for _, prop in ipairs(props) do
    uw.log("  - " .. prop)
end
```

#### `uw.find_assets(search_term, [asset_type]) → {asset_path, ...}`

Search for assets by name or type.

**Parameters:**
- `search_term` (string) — Name pattern to match
- `asset_type` (string, optional) — Filter by type (e.g. "StaticMesh")

**Returns:** Array of asset paths

**Example:**
```lua
local meshes = uw.find_assets("door", "StaticMesh")
for _, mesh_path in ipairs(meshes) do
    uw.log("Found mesh: " .. mesh_path)
end
```

### Debug & Utility

#### `uw.log(message)`

Print message to UE output log.

**Parameters:**
- `message` (string) — Message to log

**Example:**
```lua
uw.log("Hello from Lua!")
uw.log("Version: " .. tostring(123))
```

#### `uw.warn(message)`

Print warning to UE output log.

**Parameters:**
- `message` (string) — Warning message

**Example:**
```lua
if uw.get_player_count() < 2 then
    uw.warn("Not enough players to start match!")
end
```

#### `uw.seed(seed_int)`

Seed the per-VM deterministic PRNG (`FRandomStream`) backing `uw.random()` so procedural scripts and replays produce identical results across runs.

**Parameters:**
- `seed_int` (integer) — Seed value

**Example:**
```lua
uw.seed(424242)
local a = uw.random(0, 100)
uw.seed(424242)
local b = uw.random(0, 100)
assert(a == b)
```

#### `uw.random(min, max) → number`

Generate a deterministic floating-point random number in `[min, max]` from the VM's `FRandomStream` (seeded via `uw.seed()`).

**Parameters:**
- `min`, `max` (number) — Range

**Returns:** Random integer in range

**Example:**
```lua
local spawn_count = uw.random(5, 15)
for i = 1, spawn_count do
    local x = uw.random(-1000, 1000)
    local y = uw.random(-1000, 1000)
    uw.spawn("/Script/UWObjects.UWPickup", x, y, 50)
end
```

## Complete Examples

### Example 1: Simple Level Setup

Create a switch-door puzzle:

```lua
-- Spawn switch
local switch = uw.spawn("/Script/UWObjects.UWSwitch", 0, 0, 50)
uw.set_property(switch, "SwitchType", "Toggle")

-- Spawn door
local door = uw.spawn("/Script/UWObjects.UWDoor", 500, 0, 50)
uw.set_property(door, "DoorType", "Swing")

-- Wire them
uw.connect(switch, door)

uw.progress("Switch-door puzzle created!")
```

### Example 2: Spawner Wave Configuration

Spawn enemies in waves:

```lua
uw.progress("Configuring spawner...")

local spawner = uw.spawn("/Script/UWObjects.UWSpawner", 0, 0, 100)
uw.set_property(spawner, "SpawnMode", "Wave")
uw.set_property(spawner, "WaveDelay", 30)
uw.set_property(spawner, "ActorsPerWave", 5)
uw.set_property(spawner, "MaxAlive", 20)

uw.progress("Spawner configured. Waves spawn every 30 seconds")
```

### Example 3: Procedural Prop Placement

Randomly scatter pickups across a zone:

```lua
local num_pickups = 50
local spawn_radius = 2000

uw.progress("Generating pickups...")

for i = 1, num_pickups do
    local angle = (i / num_pickups) * 6.28  -- 0 to 2π
    local dist = uw.random(500, spawn_radius)

    local x = math.cos(angle) * dist
    local y = math.sin(angle) * dist
    local z = 50

    uw.spawn("/Script/UWObjects.UWPickup", x, y, z)

    if i % 10 == 0 then
        uw.progress(string.format("Placed %d/%d pickups", i, num_pickups))
    end
end

uw.progress("Pickup placement complete!")
```

### Example 4: Conditional Level Building

Adjust level based on difficulty:

```lua
local difficulty = uw.get_variable("GameDifficulty") or "Normal"

if difficulty == "Easy" then
    local num_enemies = 5
    uw.progress("Easy: Spawning " .. num_enemies .. " enemies")
    for i = 1, num_enemies do
        uw.spawn("/Script/UWAI.UWAICharacter", i*200, 0, 50)
    end
elseif difficulty == "Hard" then
    local num_enemies = 15
    uw.progress("Hard: Spawning " .. num_enemies .. " enemies")
    for i = 1, num_enemies do
        uw.spawn("/Script/UWAI.UWAICharacter", i*100, i*100, 50)
    end
else
    uw.log("Unknown difficulty: " .. difficulty)
end
```

### Example 5: Signal Chain Creation

Create complex logic gates:

```lua
-- Spawn 2 switches
local switch1 = uw.spawn("/Script/UWObjects.UWSwitch", 0, 0, 50)
local switch2 = uw.spawn("/Script/UWObjects.UWSwitch", 300, 0, 50)

-- Spawn AND gate
local and_gate = uw.spawn("/Script/UWObjects.UWLogicGate", 600, 0, 50)
uw.set_property(and_gate, "GateType", "AND")

-- Spawn door
local door = uw.spawn("/Script/UWObjects.UWDoor", 1000, 0, 50)

-- Wire: Switch1 & Switch2 → AND → Door
uw.connect(switch1, and_gate)
uw.connect(switch2, and_gate)
uw.connect(and_gate, door)

uw.progress("AND gate puzzle: both switches must be pressed to open door")
```

## Security Model

The Lua runtime is sandboxed:

| Library | Allowed | Blocked |
|---------|---------|---------|
| **io** | No | File read/write (configure `bAllowIO`) |
| **os** | No | System commands (configure `bAllowOS`) |
| **debug** | No | Debug hooks |
| **uw** | Yes | All world manipulation functions |
| **math** | Yes | Trigonometry, random, etc. |
| **string** | Yes | String operations |
| **table** | Yes | Table operations |
| **Execution time** | 5s max | Wall-clock deadline (configure `MaxExecutionTime`) |
| **Instruction quota** | 500,000 max | Preemptive `LUA_MASKCOUNT` hook (step 500); infinite loops abort in ~15 ms (`MaxInstructionsPerExecution`) |
| **VM memory cap** | 16 MB max | Per-VM heap budget checked via `lua_gc(LUA_GCCOUNT)` (`MaxMemoryKB`) |
| **Spawn rate** | 100/sec max | Rolling per-second + per-execution spawn cap + `UWClassAllowlist` (`MaxSpawnsPerSecond`) |
| **Signal chain budget** | 1,000/chain | Max depth 64 AND max 1,000 total dispatches per root signal chain (`UWSignal::MaxDispatchesPerChain`) |
| **Global isolation** | Resettable | `ResetGlobals()` restores stdlib and re-strips `load`/`loadstring`/`dofile`/`loadfile`/`require`/`package`/`string.dump` |

### Why Sandbox?

- Prevents malicious AI agents from reading files
- Prevents system command execution
- Prevents infinite loops crashing the engine
- Only whitelisted world-manipulation APIs exposed

## Performance Notes

- Spawning 1000+ actors via Lua is slow (use batch API for bulk operations)
- Queries on very large worlds (10,000+ actors) may stall
- Signal chains deeper than 64 hops are rejected
- Undo/redo history limited to ~1000 commands

For bulk operations, prefer HTTP API `/api/batch` endpoint.

## Troubleshooting

| Error | Cause | Fix |
|-------|-------|-----|
| "uw.spawn: invalid class" | Class path doesn't exist | Check class spelling and prefix (e.g. `/Script/UWObjects.UWSwitch`) |
| "Actor not found" | Actor ID wrong or actor deleted | Verify actor ID returned from spawn, don't reuse deleted IDs |
| "Signal depth exceeded" | Chain longer than 64 hops | Simplify signal routing (break into multiple scenes) |
| "Lua error: script timeout" | Infinite loop or too much work | Check loops, reduce actor count, use batching |
| "Property type mismatch" | Setting wrong type to property | Check property type in editor (e.g. float vs. string) |

## Further Reading

- **[README.md](README.md)** — Main plugin overview, HTTP API, game modes
- **[PRIMITIVES.md](PRIMITIVES.md)** — Properties and signal behavior for each primitive
- **[TAG_TAXONOMY_COMPACT.md](TAG_TAXONOMY_COMPACT.md)** — All 2,933 gameplay tags for queries and filtering
- **[WORLD_TEXT.md](WORLD_TEXT.md)** — `*.uworld.json` format, `uw:*` aliases, and World Style Bible
- **[IRIS_REPLICATION.md](IRIS_REPLICATION.md)** — UE 5.9 Iris networking & view-cone prioritizer profile
