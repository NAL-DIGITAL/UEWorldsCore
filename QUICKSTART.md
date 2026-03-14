# Quick Start — Build a Test Level

This guide walks you through building a playable test level in ~30 minutes using UEWorldsCore primitives. No C++ required — everything is configured in the editor.

**What you'll build:** A small arena with doors, switches, moving platforms, a teleporter, pickups, an enemy spawner, and a Deathmatch game mode.

---

## Prerequisites

- Unreal Engine 5.7
- UEWorldsCore plugin enabled in your `.uproject`
- ALS plugin (for character)
- Flow plugin (for visual scripting, optional)

---

## Step 1 — Create the Level

1. **File → New Level → Empty Open World** (or Basic)
2. Add a floor: **Place Actors → Shapes → Cube**, scale to `(20, 20, 0.1)` at Z=0
3. Add a `PlayerStart` actor somewhere on the floor
4. **Save** the level as `TestArena`

---

## Step 2 — Set the Game Mode

1. **World Settings → GameMode Override** → select `UWDeathmatchGameMode`
2. In the Details panel:

| Property | Value | Why |
|----------|-------|-----|
| Deathmatch Type | `FFA` | Free-for-all |
| Kill Limit | `10` | First to 10 kills wins |
| Time Limit | `300` | 5-minute rounds |
| Warmup Time | `5` | Quick warmup |
| Min Players To Start | `1` | Solo testing |
| Respawn Delay | `2` | Fast respawns |

3. **Default Pawn Class** → `UWCharacter` (or your Blueprint based on it)

> If you don't see UWCharacter, create a Blueprint: **Content Browser → Blueprint Class → UWCharacter** → name it `BP_TestCharacter`, set it as Default Pawn.

---

## Step 3 — Door + Switch (Signal System)

This is the core mechanic: **a Switch sends a signal to a Door**.

### Place a Door

1. **Place Actors → All Classes** → search `UWDoor` → drag into the level
2. Add a visible mesh: In Details → **Add Component → Static Mesh** → set to a door-shaped mesh (or `SM_Cube` scaled to `(0.1, 1, 2)`)
3. Configure in Details:

| Property | Value |
|----------|-------|
| **Primitive ID** | `Door_Main` |
| **Door Type** | `Slide` |
| **Slide Offset** | `(0, 0, 250)` |
| **Open Time** | `1.5` |
| **Auto Close** | `true` |
| **Open Duration** | `5.0` |
| **Locked** | `true` |

### Place a Switch

1. Search `UWSwitch` → drag near the door
2. Add a mesh component (small cube or button shape)
3. Configure:

| Property | Value |
|----------|-------|
| **Primitive ID** | `Switch_Door` |
| **Switch Type** | `Toggle` |
| **Interaction Prompt** | `"Open Door"` |

### Connect Them

4. Select the Switch (`Switch_Door`)
5. In Details → **Connected Primitives** → click `+` → pick the Door actor from the level
6. **Done.** When the player interacts with the Switch, it sends a signal to the Door, which opens.

> **How it works:** `UWSwitch::Activate()` → `SendSignal("Activated", Payload)` → iterates `ConnectedPrimitives` → `UWDoor::ReceiveSignal()` → opens the door.

---

## Step 4 — Pressure Plate + Platform

A weight-activated plate that moves a platform.

### Place a Platform

1. Search `UWPlatform` → drag into the level
2. Add a mesh (flat cube: `(2, 2, 0.2)`)
3. Configure:

| Property | Value |
|----------|-------|
| **Primitive ID** | `Platform_Lift` |
| **Movement Mode** | `Triggered` |
| **Move Speed** | `150` |
| **Start On Activate** | `true` |
| **Return On Deactivate** | `true` |
| **Carry Passengers** | `true` |

4. **Waypoints** array → add 2 entries:
   - Waypoint 0: current position (ground level)
   - Waypoint 1: position 500 units above (`Z + 500`)

### Place a Pressure Plate

1. Search `UWPressurePlate` → drag onto the floor near the platform
2. Add a flat mesh (thin disc or plate shape)
3. Configure:

| Property | Value |
|----------|-------|
| **Primitive ID** | `Plate_Lift` |
| **Required Weight** | `1.0` |
| **Activation Delay** | `0.2` |

4. **Connected Primitives** → add the Platform actor

**Result:** Step on the plate → platform rises. Step off → platform returns.

---

## Step 5 — Teleporter Pair

Two linked teleporters for instant travel.

1. Search `UWTeleporter` → place TWO in the level, far apart
2. Configure Teleporter A:

| Property | Value |
|----------|-------|
| **Primitive ID** | `Teleport_A` |
| **Linked Teleporter** | pick Teleporter B |
| **Teleport Mode** | `Fade` |
| **Fade Duration** | `0.3` |
| **Cooldown** | `2.0` |
| **Teleport On Overlap** | `true` |

3. Configure Teleporter B:

| Property | Value |
|----------|-------|
| **Primitive ID** | `Teleport_B` |
| **Linked Teleporter** | pick Teleporter A |
| *(same settings)* | |

4. Add a visual indicator (Niagara particle, glowing mesh, etc.) to each

**Result:** Walk into A → fade → appear at B (and vice versa).

---

## Step 6 — Pickups (Health + Key)

### Health Pickup

1. Search `UWPickup` → place on the arena floor
2. Configure:

| Property | Value |
|----------|-------|
| **Primitive ID** | `Pickup_Health` |
| **Pickup Type** | `Consumable` |
| **Item Display Name** | `"Health Pack"` |
| **Modify Metric** | `true` |
| **Metric Key** | `Health` |
| **Metric Value** | `50.0` |
| **Respawns** | `true` |
| **Respawn Time** | `15.0` |
| **Rotation Speed** | `90` |
| **Bob Amplitude** | `10` |

### Key Pickup (for the locked door)

1. Place another `UWPickup`:

| Property | Value |
|----------|-------|
| **Primitive ID** | `Pickup_Key` |
| **Pickup Type** | `Key` |
| **Item ID** | `Key_Main` |
| **Item Display Name** | `"Door Key"` |
| **One Time Per Player** | `true` |
| **Respawns** | `false` |

Now the Door from Step 3 (`Required Key ID = Key_Main`) can be unlocked by collecting this key.

---

## Step 7 — Enemy Spawner

1. Search `UWSpawner` → place in a corner of the arena
2. Configure:

| Property | Value |
|----------|-------|
| **Primitive ID** | `Spawner_Enemies` |
| **Spawn Mode** | `Wave` |
| **Actors Per Wave** | `3` |
| **Wave Delay** | `15.0` |
| **Total Waves** | `5` |
| **Max Alive** | `6` |
| **Scale Waves** | `true` |
| **Wave Scale Amount** | `1` |
| **Spawn Radius** | `300` |
| **Snap To Ground** | `true` |

3. **Spawn Entries** → click `+`:
   - **Actor Class**: your enemy Blueprint (or any AI pawn)
   - **Weight**: `1.0`

4. Connect a Switch to start the spawner:
   - Place a new `UWSwitch` with `Primitive ID = Switch_Arena`
   - **Connected Primitives** → add the Spawner

**Result:** Player flips the switch → waves of enemies spawn, scaling up each wave.

---

## Step 8 — Logic Chain (Counter + Gate)

Make a door that only opens after activating 3 switches.

### Place a Counter

1. Search `UWCounter` → place in the level (hidden)

| Property | Value |
|----------|-------|
| **Primitive ID** | `Counter_3Switches` |
| **Target Count** | `3` |

### Place a Gate

1. Search `UWLogicGate` → place (hidden)

| Property | Value |
|----------|-------|
| **Primitive ID** | `Gate_Final` |

### Place 3 Switches

Create 3 `UWSwitch` actors (`Switch_A`, `Switch_B`, `Switch_C`) with `SwitchType = OneShot`.

### Wire them up

```
Switch_A ──→ Counter_3Switches ──→ Gate_Final ──→ Door_Secret
Switch_B ──→ ↗
Switch_C ──→ ↗
```

1. Each Switch's **Connected Primitives** → add the Counter
2. Counter's **Connected Primitives** → add a new `UWDoor` (`Door_Secret`)

**Result:** All 3 switches must be activated. Counter increments on each signal. At 3, it fires → door opens.

---

## Step 9 — Timer (Optional)

Add a countdown timer that disables all spawners when it expires.

1. Search `UWGameTimer` → place in the level

| Property | Value |
|----------|-------|
| **Primitive ID** | `Timer_Arena` |
| **Duration** | `120.0` |

2. **Connected Primitives** → add `Spawner_Enemies`

The timer sends a signal when it completes, which can deactivate connected primitives.

---

## Step 10 — Test It

1. **Play in Editor** (PIE) or **Standalone Game**
2. Verify each mechanic:

| Test | Expected |
|------|----------|
| Walk to Switch → Interact | Door slides open |
| Step on Pressure Plate | Platform rises |
| Step off Pressure Plate | Platform lowers |
| Walk into Teleporter A | Fade → appear at B |
| Collect Health Pack | Health increases by 50 |
| Collect Key → go to locked Door | Door unlocks and opens |
| Flip Arena Switch | Enemies start spawning in waves |
| Activate all 3 OneShot switches | Secret door opens |

---

## Signal Connection Summary

```
[Switch_Door] ────────→ [Door_Main] (locked, needs Key_Main)
[Plate_Lift] ─────────→ [Platform_Lift] (triggered, moves up)
[Teleport_A] ←────────→ [Teleport_B] (linked pair)
[Switch_Arena] ───────→ [Spawner_Enemies] (wave spawner)
[Switch_A] ───┐
[Switch_B] ───┼──────→ [Counter_3Switches] ──→ [Door_Secret]
[Switch_C] ───┘
[Timer_Arena] ────────→ [Spawner_Enemies] (deactivate on timeout)
```

---

## Next Steps

### Add FlowGraph Logic

For more complex behavior, use **FlowGraph** (visual scripting):

1. Create a **Flow Asset** in Content Browser
2. Add nodes like:
   - `UWFlowNode_Primitive` — control any primitive by ID
   - `UWFlowNode_SpawnActor` — spawn actors dynamically
   - `UWFlowNode_Quest` — start/advance quests
   - `UWFlowNode_Notification` — show messages
   - `UWFlowNode_AddScore` — award points
   - `UWFlowNode_OnZoneEvent` — react to zone enter/exit

3. Place a **FlowComponent** on an actor in the level and assign your Flow Asset

### Create a GameFeature

To package your level for distribution:

```
Plugins/GameFeatures/GF_MyLevel/
├── GF_MyLevel.uplugin
│   └── Plugins: [{ "Name": "UEWorldsCore", "Enabled": true }]
├── Content/
│   └── Maps/TestArena.umap
└── Source/GF_MyLevel/           ← optional, only if you need C++
    └── GF_MyLevel.Build.cs
        └── PublicDependencyModuleNames: "UEWorldsCore", "UEWorldsGameplay"
```

### Subclass in C++

```cpp
// Custom game mode with zone control scoring
UCLASS()
class AMyZoneControlMode : public AUWGameModeBase
{
    GENERATED_BODY()

    virtual void OnGameEvent(const FUWEventPayload& Event) override
    {
        if (Event.EventID == "ZoneCaptured")
        {
            // Award 100 points to capturing team
            AddScore(Event.Instigator, 100);
        }
    }
};
```

### Subclass in Blueprint

1. **Content Browser → Blueprint Class** → search parent class (e.g., `UWDoor`)
2. Override events: `On Activated`, `On Signal Received`, `On Primitive Reset`
3. Add custom visuals, sounds, effects
4. Place your Blueprint instead of the C++ class

---

## Troubleshooting

| Problem | Solution |
|---------|----------|
| Switch doesn't open door | Check **Connected Primitives** on the Switch points to the Door |
| Door won't unlock | Verify `Required Key ID` matches the Pickup's `Item ID` exactly |
| Platform doesn't move | Ensure **Waypoints** has at least 2 entries with different positions |
| Teleporter not working | Check both teleporters have **Linked Teleporter** set to each other |
| Character can't interact | Verify `Interaction Capability = Full` and `Interaction Range > 0` on character |
| Spawner not spawning | Check **Spawn Entries** has at least one valid Actor Class |
| Game mode not active | Verify **World Settings → GameMode Override** is set |
| Primitives not registering | They auto-register in BeginPlay via UUWSubsystem. Check the Output Log for errors |
