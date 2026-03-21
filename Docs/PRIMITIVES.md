# Primitives Reference

Complete specification of all 32 UEWorldsCore primitives. Class paths use format: `/Script/UWObjects.UW<Name>`.

## Quick Index

**Interaction:** Switch, Door, PressurePlate, SequenceLock
**Movement & Transport:** Platform, FallingPlatform, Teleporter, BouncePad, ConveyorBelt, MovableBlock
**Spawn & Collection:** Spawner, Pickup, Checkpoint, GoalVolume
**Logic & Control:** LogicGate, Counter, GameTimer
**Damage & Environmental:** LaserEmitter, LaserMirror, DestructibleObject, EffectVolume, Water, Zone
**Special Purpose:** DanceFloor, PhotoSpot, SeatableObject, SwingPoint, CinematicTrigger, Ball, TDLane, TowerBase, PatrolPath, MusicPlayer, BoostPickup

---

## Interaction Primitives

### UWSwitch

Interactive switch/button. Supports toggle, momentary, and one-shot behaviors.

**Class Path:** `/Script/UWObjects.UWSwitch`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `SwitchType` | Enum | Toggle | Toggle / Momentary / OneShot |
| `Cooldown` | Float | 0.5 | Seconds between activations |
| `InteractionPromptText` | Text | "Press E" | Shown when player is in range |
| `bActive` | Bool | true | Can player interact? |

**Signal IN:**
- Any signal → toggles state (if SwitchType = Toggle)
- "Activate" → forces ON
- "Deactivate" → forces OFF

**Signal OUT:**
- "Switched" → when state changes
- "SwitchedOn" → when turned ON
- "SwitchedOff" → when turned OFF

**Example Wiring:**
```
Player interacts → Switch → Door opens
Counter reaches target → Switch state changes
```

---

### UWDoor

Interactive door with multiple animation types. Can be locked, require keys, or respond to signals.

**Class Path:** `/Script/UWObjects.UWDoor`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `DoorType` | Enum | Swing | Slide / Swing / Double / Animated |
| `bLocked` | Bool | false | Is door locked? |
| `RequiredKeyID` | Name | "" | Key item required to unlock |
| `OpenTime` | Float | 1.0 | Seconds to fully open |
| `bAutoClose` | Bool | true | Automatically close after opening? |
| `OpenDuration` | Float | 3.0 | Seconds to stay open before auto-close |
| `OpenDistance` | Float | 90.0 | For Swing: hinge rotation in degrees |

**Signal IN:**
- Any signal → "Open" door
- "Open" → force open
- "Close" → force close
- "Toggle" → toggle state

**Signal OUT:**
- "DoorStateChanged" → when state changes (with new state in payload)
- "DoorOpened" → when fully open
- "DoorClosed" → when fully closed

**State Enum:** Closed, Opening, Open, Closing

**Example Wiring:**
```
Switch → Door (opens on switch activation)
Player stands on Pressure Plate → Door opens automatically
```

---

### UWPressurePlate

Weight-sensitive platform. Triggers when actor overlaps with sufficient weight/mass.

**Class Path:** `/Script/UWObjects.UWPressurePlate`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `RequiredWeight` | Float | 1.0 | Minimum actor weight (kg) to trigger |
| `ActivationDelay` | Float | 0.0 | Seconds to wait before triggering |
| `RequiredActorClass` | Class | null | If set, only this class activates plate |
| `bRequirePlayer` | Bool | false | Only player can activate? |
| `bToggleBehavior` | Bool | false | Toggle on/off or oneshot? |

**Signal IN:**
- Automatic (overlap-based, no input signal needed)

**Signal OUT:**
- "Pressed" → when weight threshold met
- "Released" → when actor leaves
- "WeightChanged" → payload contains current weight

**Example Wiring:**
```
Player steps on Pressure Plate → Platform moves
Enemy triggers Pressure Plate → Spawner activates
Multiple actors on plate (cumulative weight) → Counter increments
```

---

### UWSequenceLock

Puzzle lock requiring correct sequence of inputs.

**Class Path:** `/Script/UWObjects.UWSequenceLock`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `RequiredSequence` | Array | [] | List of switch/button IDs in correct order |
| `bResetOnWrongInput` | Bool | true | Reset sequence if wrong input? |
| `ResetDelay` | Float | 2.0 | Seconds before reset |

**Signal IN:**
- "Input" → append to sequence (relayed from connected switches)

**Signal OUT:**
- "SequenceProgressed" → correct input received
- "SequenceReset" → wrong input, resetting
- "Unlocked" → complete sequence entered

**Example:**
```
Configure: RequiredSequence = [Switch1, Switch2, Switch3]
Player presses switches in order → Unlocked signal fires → Door opens
Player presses wrong order → resets, must start over
```

---

## Movement & Transport Primitives

### UWPlatform

Moving platform with waypoints and multiple movement modes.

**Class Path:** `/Script/UWObjects.UWPlatform`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `MovementMode` | Enum | Loop | Loop / PingPong / OneShot / Triggered / Spline |
| `Waypoints` | Array | [] | FUWPlatformWaypoint array (Location, Rotation, WaitTime, SpeedOverride) |
| `MoveSpeed` | Float | 200 | Default speed in cm/s |
| `bCarryPassengers` | Bool | true | Carry players/objects along? |
| `SplinePath` | SplineComponent | null | (Spline mode) Spline to follow |

**Signal IN:**
- Any signal → Start moving (if mode = Triggered)
- "Start" → begin moving
- "Stop" → pause movement
- "Reset" → return to start waypoint

**Signal OUT:**
- "WaypointReached" → reached a waypoint
- "MovementStarted" → began moving
- "MovementStopped" → stopped

**Movement Modes:**
- **Loop:** Continuously cycle waypoints A→B→C→A
- **PingPong:** A→B→C→B→A
- **OneShot:** A→B→C (stop)
- **Triggered:** Wait for signal, then move one cycle
- **Spline:** Follow Spline component path

**Example Wiring:**
```
Player steps on Pressure Plate → Platform moves to second waypoint
Switch activated → Platform returns to start waypoint
Checkpoint reached → Platform unlocks next section
```

---

### UWFallingPlatform

Platform that falls when walked on, then resets.

**Class Path:** `/Script/UWObjects.UWFallingPlatform`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `FallDelay` | Float | 1.0 | Seconds before platform falls after activation |
| `FallSpeed` | Float | 800 | cm/s downward speed |
| `bResetAfterFall` | Bool | true | Teleport back to start? |
| `ResetDelay` | Float | 3.0 | Seconds before reset after hitting bottom |
| `FallDistance` | Float | 5000 | Maximum fall distance before stopping |

**Signal IN:**
- Automatic (triggered by overlap)
- "Reset" → manually reset platform

**Signal OUT:**
- "PlayerTrigger" → player stepped on platform
- "PlatformFell" → reached bottom
- "PlatformReset" → back in starting position

**Example Wiring:**
```
Player jumps on platform → timer starts → platform falls
Player lands below, checkpoint resets them
Multiple platforms in sequence = platformer challenge
```

---

### UWTeleporter

Instant or animated teleportation between two locations.

**Class Path:** `/Script/UWObjects.UWTeleporter`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `LinkedTeleporter` | Actor Ref | null | Destination teleporter (or set Location directly) |
| `DestinationLocation` | Vector | (0,0,0) | Fallback if no LinkedTeleporter |
| `TeleportMode` | Enum | Instant | Instant / Fade / Portal |
| `Cooldown` | Float | 1.0 | Seconds between teleports |
| `bTeleportOnOverlap` | Bool | true | Automatic or requires activation? |
| `RequiredTags` | TagContainer | empty | Required actor tags to teleport |

**Signal IN:**
- Automatic (overlap)
- "Teleport" → force teleport

**Signal OUT:**
- "PreTeleport" → about to teleport
- "PostTeleport" → just arrived at destination

**Modes:**
- **Instant:** Instant relocation
- **Fade:** Fade out → relocate → fade in
- **Portal:** Visual portal effect + relocate

**Example Wiring:**
```
Player overlaps Teleporter A → instantly appears at Teleporter B
Trigger → Player hits Teleporter → respawns at checkpoint
One-way teleporter (set DestinationLocation only)
```

---

### UWBouncePad

Spring/trampoline that launches actors upward.

**Class Path:** `/Script/UWObjects.UWBouncePad`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `LaunchVelocity` | Vector | (0,0,1500) | XYZ velocity in cm/s |
| `bOverrideVelocity` | Bool | false | Replace actor velocity or add to it? |
| `CooldownTime` | Float | 0.2 | Seconds between bounces |
| `bScaleByMass` | Bool | true | Heavier actors bounce less? |

**Signal IN:**
- Automatic (overlap)
- "Launch" → force launch

**Signal OUT:**
- "ActorLaunched" → actor was bounced

**Example Wiring:**
```
Player lands on BouncePad → launched upward to platform
Multiple pads chained → momentum-based puzzle
Waypoint in jump sequence
```

---

### UWConveyorBelt

Moving surface that carries actors along its direction.

**Class Path:** `/Script/UWObjects.UWConveyorBelt`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `BeltDirection` | Vector | (1,0,0) | Direction to move actors (normalized) |
| `BeltSpeed` | Float | 500 | cm/s movement speed |
| `bAffectPlayers` | Bool | true | Carry players? |
| `bAffectObjects` | Bool | true | Carry physics objects? |

**Signal IN:**
- "Start" → begin moving
- "Stop" → pause belt

**Signal OUT:**
- "BeltActive" → belt is moving

**Example Wiring:**
```
Factory puzzle: conveyor carries objects toward goal
Player rides belt to reach upper platform
Combine with moving platform for momentum challenges
```

---

### UWMovableBlock

Physics-based block that players/objects can push.

**Class Path:** `/Script/UWObjects.UWMovableBlock`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `bMovable` | Bool | true | Can be pushed? |
| `Mass` | Float | 100 | Object mass in kg |
| `bCanRotate` | Bool | false | Allow rotation when pushed? |
| `DragCoefficient` | Float | 0.1 | Friction/drag amount |

**Signal IN:**
- Automatic (physics-based)

**Signal OUT:**
- "BlockMoved" → moved from rest

**Example Wiring:**
```
Puzzle: push block onto Pressure Plate to open door
Physics-based dungeon puzzles
Multi-block sliding puzzles
```

---

## Spawn & Collection Primitives

### UWSpawner

Actor spawner with multiple spawn modes and waves.

**Class Path:** `/Script/UWObjects.UWSpawner`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `SpawnMode` | Enum | Once | Once / Continuous / Wave / Triggered / Respawn |
| `SpawnEntries` | Array | [] | What to spawn (actor class, optional data) |
| `MaxAlive` | Int | 10 | Max concurrent spawned actors |
| `SpawnInterval` | Float | 5.0 | Continuous mode: spawn every N seconds |
| `WaveDelay` | Float | 30.0 | Wave mode: seconds between waves |
| `ActorsPerWave` | Int | 5 | Wave mode: actors per wave |

**Signal IN:**
- "SpawnOne" → spawn single actor
- "StartSpawning" → begin continuous/wave spawning
- "StopSpawning" → pause spawning

**Signal OUT:**
- "ActorSpawned" → actor created (relatedActor = new actor)
- "WaveStarted" → wave began
- "MaxAliveReached" → cannot spawn, at limit

**Spawn Modes:**
- **Once:** Single spawn, then stop
- **Continuous:** Spawn every SpawnInterval seconds
- **Wave:** Spawn ActorsPerWave every WaveDelay seconds
- **Triggered:** Spawn on signal
- **Respawn:** When spawned actor dies, respawn it

**Example Wiring:**
```
Survival mode: Spawner continuously spawns enemies, MaxAlive = 10
Tutorial: Spawner fires once to create initial enemy
Boss fight: Spawner switches to Wave mode, minions arrive in 3-enemy groups
```

---

### UWPickup

Collectible item primitive.

**Class Path:** `/Script/UWObjects.UWPickup`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `PickupType` | Enum | Consumable | Consumable / Key / Collectible / Equipment / Quest / Custom |
| `ItemID` | Name | "" | Unique item identifier |
| `ItemDisplayName` | Text | "" | UI display name |
| `Amount` | Int | 1 | Quantity given on pickup |
| `bOneTimePerPlayer` | Bool | false | Only pickable once per player? |
| `bRespawns` | Bool | true | Reappear after collection? |
| `RespawnTime` | Float | 10 | Seconds to respawn |
| `MetricKey` | Name | "" | Metric to increment on collection (e.g. "Health") |
| `MetricAmount` | Float | 0 | Amount to add to metric |

**Signal IN:**
- Automatic (overlap)
- "Reset" → respawn if consumed

**Signal OUT:**
- "PickupCollected" → actor collected it
- "PickupRespawned" → back in world

**Pickup Types:**
- **Consumable:** Health, ammo, etc. (one-time use)
- **Key:** Opens doors/locks
- **Collectible:** Currency, achievements
- **Equipment:** Weapons, armor
- **Quest:** Quest-critical item
- **Custom:** User-defined

**Example Wiring:**
```
Collect 3 health pickups to unlock door (Counter + Pickup)
Quest item pickup triggers objective update
Currency pickups increment player wallet (MetricKey = "Gold")
```

---

### UWCheckpoint

Race checkpoint for tracking progress.

**Class Path:** `/Script/UWObjects.UWCheckpoint`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `CheckpointIndex` | Int | 0 | Checkpoint number in sequence |
| `Reward` | Int | 0 | Points awarded when reached |
| `bMandatory` | Bool | true | Must hit this checkpoint? |

**Signal IN:**
- Automatic (overlap)

**Signal OUT:**
- "CheckpointReached" → player reached checkpoint

**Example Wiring:**
```
Race mode: Player hits checkpoints in order
Reward system: each checkpoint = bonus points
Custom races: non-linear checkpoint sequences
```

---

### UWGoalVolume

Win condition volume. Reaching it completes the objective.

**Class Path:** `/Script/UWObjects.UWGoalVolume`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `GoalID` | Name | "Goal" | Identifier for objective |
| `RequiredPlayersToComplete` | Int | 1 | How many players must enter to complete? |
| `Reward` | Int | 1000 | Points for completion |
| `bAutoEndMatch` | Bool | true | End match when reached? |

**Signal IN:**
- Automatic (overlap)
- "Complete" → force completion

**Signal OUT:**
- "GoalReached" → objective complete

**Example Wiring:**
```
Race: reach GoalVolume to finish race
CTF: carry flag to enemy goal
Dungeon: reach exit to complete level
King of Hill: return flag to base goal
```

---

## Logic & Control Primitives

### UWLogicGate

Boolean logic gate (AND, OR, NOT, XOR, NAND, NOR).

**Class Path:** `/Script/UWObjects.UWLogicGate`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `GateType` | Enum | AND | AND / OR / NOT / XOR / NAND / NOR |
| `InputPrimitives` | Array | [] | Input sources (other primitives) |
| `bAutoOutput` | Bool | true | Send output signal automatically? |

**Signal IN:**
- Signal from any InputPrimitive → recalculates state

**Signal OUT:**
- "OutputChanged" → logic result changed
- "OutputTrue" → condition met
- "OutputFalse" → condition not met

**Gate Types:**
- **AND:** All inputs true → true
- **OR:** Any input true → true
- **NOT:** Inverts single input
- **XOR:** Exactly one input true → true
- **NAND:** NOT(AND)
- **NOR:** NOT(OR)

**Example Wiring:**
```
AND gate: (Switch1 AND Switch2) → Door (both must be ON)
OR gate: (Button1 OR Button2) → Spawner (either can trigger)
NOT gate: Inverts signal state
XOR gate: Exactly one switch must be pressed
```

---

### UWCounter

Event counter with threshold detection.

**Class Path:** `/Script/UWObjects.UWCounter`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `TargetCount` | Int | 5 | Count to reach before firing |
| `bResetOnTarget` | Bool | false | Reset to zero after reaching target? |
| `bCountDown` | Bool | false | Count down instead of up? |
| `MinCount` | Int | 0 | Minimum value (clamped) |
| `MaxCount` | Int | 999 | Maximum value (clamped) |

**Current State:**
- `CurrentCount` — current counter value (replicated)

**Signal IN:**
- Any signal → Increment (or decrement if bCountDown)
- "Increment" → add 1
- "Decrement" → subtract 1
- "Add" → add payload value
- "Reset" → set to 0

**Signal OUT:**
- "CountChanged" → count value changed
- "TargetReached" → reached TargetCount
- "CounterReset" → reset to zero

**Example Wiring:**
```
Collect 3 pickups → Counter increments 3× → TargetReached fires → Door opens
Countdown timer: bCountDown=true, TargetCount=0 (counts down to 0)
Progress tracker: connects multiple sources, fires at milestones (25%, 50%, 75%, 100%)
```

---

### UWGameTimer

Countdown, repeating, or stopwatch timer.

**Class Path:** `/Script/UWObjects.UWGameTimer`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `TimerMode` | Enum | Countdown | Countdown / Repeating / Stopwatch |
| `Duration` | Float | 30 | Timer duration in seconds |
| `bAutoStart` | Bool | false | Start automatically on begin play? |
| `TickInterval` | Float | 1.0 | Update frequency in seconds |
| `bRunOnServer` | Bool | true | Run on server (multiplayer)? |

**Current State:**
- `RemainingTime` — time left (for Countdown mode)
- `ElapsedTime` — time elapsed (for Stopwatch)

**Signal IN:**
- "Start" → begin timer
- "Stop" → pause timer
- "Pause" → same as stop
- "Resume" → unpause
- "Reset" → reset to 0 or Duration

**Signal OUT:**
- "TimerFired" → time expired (Countdown) or fired (Repeating)
- "TimerStarted" → timer began
- "TimerStopped" → timer paused
- "TimerCompleted" → (Countdown only) duration reached

**Timer Modes:**
- **Countdown:** Starts at Duration, counts down to 0
- **Repeating:** Fires every Duration seconds
- **Stopwatch:** Counts up from 0

**Example Wiring:**
```
Match timer: Countdown for 300s, auto-start, fires "TimerCompleted" when time's up
Wave spawn: Repeating timer fires "TimerFired" every 30s to trigger Spawner
Stopwatch: track elapsed time for speedrun records
Round timer: Countdown with UI display of remaining time
```

---

## Damage & Environmental Primitives

### UWLaserEmitter

Emits a laser beam that damages actors in its path.

**Class Path:** `/Script/UWObjects.UWLaserEmitter`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `BeamDirection` | Vector | (1,0,0) | Direction of laser (normalized) |
| `MaxBeamLength` | Float | 5000 | Maximum distance in cm |
| `BeamColor` | LinearColor | Red | Laser color |
| `DamagePerSecond` | Float | 10 | DPS to actors in beam |
| `BeamWidth` | Float | 2.0 | Beam thickness in cm |
| `bActive` | Bool | true | Laser is firing? |

**Signal IN:**
- "SetActive" → enable/disable laser
- "Enable" → turn on
- "Disable" → turn off
- "SetDirection" → change direction (with vector payload)

**Signal OUT:**
- "BeamHit" → beam hit an actor
- "BeamBlocked" → beam blocked by obstacle
- "ActorDamaged" → actor took damage

**Example Wiring:**
```
Laser trap: rotating emitter, damages player
Laser puzzle: beam bounces off mirrors to hit pressure plate
Security: laser grid that kills intruders
```

---

### UWLaserMirror

Reflects laser beams at 90-degree angles.

**Class Path:** `/Script/UWObjects.UWLaserMirror`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `MirrorAngle` | Float | 45 | Angle of mirror surface (degrees) |
| `bRotatable` | Bool | false | Can be rotated to redirect beam? |

**Signal IN:**
- "Rotate" → rotate mirror to redirect beam
- "SetAngle" → set mirror angle (with value payload)

**Signal OUT:**
- "BeamReflected" → beam reflected

**Example Wiring:**
```
Laser puzzle: arrange mirrors to redirect beam to target
Rotating mirror: rotates to redirect beam around obstacles
Multi-bounce: chain 3+ mirrors to reach distant pressure plate
```

---

### UWDestructibleObject

Damageable object that breaks/disappears.

**Class Path:** `/Script/UWObjects.UWDestructibleObject`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `Health` | Float | 100 | Hit points |
| `bDestroyOnZeroHealth` | Bool | true | Remove actor when destroyed? |
| `DestroyDelay` | Float | 0.5 | Seconds before actual removal |
| `RespawnTime` | Float | 0 | Auto-respawn after N seconds (0 = no respawn) |

**Signal IN:**
- "TakeDamage" → damage with payload value
- "Destroy" → force destruction

**Signal OUT:**
- "HealthChanged" → health updated
- "ObjectDestroyed" → health reached 0
- "ObjectRespawned" → respawned after time

**Example Wiring:**
```
Destructible crates: player shoots to break
Barricade: players must destroy to progress
Respawning obstacle: appears, breaks, respawns every 30s
```

---

### UWEffectVolume

Continuous damage or effect area.

**Class Path:** `/Script/UWObjects.UWEffectVolume`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `EffectType` | Enum | Damage | Damage / Heal / Slow / Freeze / Burn |
| `EffectValue` | Float | 10 | DPS, heal/s, or slow amount |
| `TickRate` | Float | 0.1 | Seconds between effect ticks |
| `bAffectPlayers` | Bool | true | Affect players? |
| `bAffectEnemies` | Bool | true | Affect enemies? |
| `bAffectObjects` | Bool | false | Affect physics objects? |

**Signal IN:**
- "Enable" → activate effect
- "Disable" → deactivate

**Signal OUT:**
- "ActorEntered" → actor entered volume
- "ActorExited" → actor left volume
- "EffectApplied" → effect tick happened

**Example Wiring:**
```
Lava pit: damage players continuously
Heal zone: regenerate health over time
Slow field: reduces player movement speed
Damage over area: poison gas, radiation zone
```

---

### UWWater

Water physics volume with buoyancy and drag.

**Class Path:** `/Script/UWObjects.UWWater`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `WaterDensity` | Float | 1.0 | Buoyancy strength |
| `DragCoefficient` | Float | 0.5 | Movement resistance in water |
| `bHarmful` | Bool | false | Damage drowning actors? |
| `DamagePerSecond` | Float | 10 | DPS while drowning |
| `SwimmingSpeedMultiplier` | Float | 0.7 | Player speed in water |

**Signal IN:**
- Automatic (overlap-based physics)

**Signal OUT:**
- "ActorEntered" → actor entered water
- "ActorExited" → actor left water
- "ActorDrowning" → actor taking damage (if harmful)

**Example Wiring:**
```
Swimming area: players can swim through
Drowning hazard: harmful water damages over time
Float mechanics: buoyant platforms in water
Water puzzle: crossing water section with moving platforms
```

---

### UWZone

Generic trigger volume (used by KotH, events, AI zones).

**Class Path:** `/Script/UEWorldsCore.UWZone`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `ZoneID` | Name | "Zone" | Unique identifier |
| `ZoneType` | Enum | Generic | Generic / KingOfHill / Arena / Checkpoint |
| `bEnableVisuals` | Bool | true | Show zone bounds? |

**Signal IN:**
- Automatic (overlap-based)

**Signal OUT:**
- "ActorEntered" → actor entered zone
- "ActorExited" → actor left zone
- "ZoneOccupied" → actors in zone
- "ZoneEmpty" → no actors in zone

**Example Wiring:**
```
KotH mode: zone is the hill
AI zones: creatures patrol within zone
Checkpoint zones: trigger objective updates
Event areas: zone enter/exit triggers story sequences
```

---

## Special Purpose Primitives

### UWDanceFloor

Rhythm/dance mechanic platform.

**Class Path:** `/Script/UWObjects.UWDanceFloor`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `BPM` | Float | 120 | Beats per minute |
| `bActive` | Bool | true | Music playing? |

**Signal OUT:**
- "BeatHit" → beat occurred (for rhythm gameplay)

---

### UWPhotoSpot

Photo mode landmark marker.

**Class Path:** `/Script/UWObjects.UWPhotoSpot`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `SpotName` | Text | "" | Display name in photo mode |
| `CameraPosition` | Vector | (0,0,0) | Suggested camera location |
| `CameraRotation` | Rotator | (0,0,0) | Suggested camera angle |

---

### UWSeatableObject

Chair/bench that players can sit on.

**Class Path:** `/Script/UWObjects.UWSeatableObject`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `MaxSitters` | Int | 1 | Seats available |
| `SitAnimation` | AnimMontage | null | Animation to play while sitting |

**Signal IN:**
- "Sit" → player sits
- "StandUp" → player leaves seat

**Signal OUT:**
- "PlayerSat" → player seated
- "PlayerLeft" → player stood up

---

### UWSwingPoint

Swing/rope mechanic.

**Class Path:** `/Script/UWObjects.UWSwingPoint`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `RopeLength` | Float | 300 | Swing rope length in cm |
| `SwingSpeed` | Float | 1.0 | Swing momentum multiplier |

---

### UWCinematicTrigger

Trigger volume that plays cinematic sequence.

**Class Path:** `/Script/UWObjects.UWCinematicTrigger`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `CinematicSequence` | LevelSequence | null | Sequence to play |
| `bAutoTrigger` | Bool | true | Play on overlap? |

**Signal IN:**
- "Play" → start cinematic
- "Stop" → stop cinematic

**Signal OUT:**
- "CinematicStarted" → sequence began
- "CinematicFinished" → sequence completed

---

### UWBall

Physics ball for sports and puzzle mechanics.

**Class Path:** `/Script/UWObjects.UWBall`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `BallMass` | Float | 10 | Kg |
| `BallRadius` | Float | 25 | Cm |
| `BallPhysicsMaterial` | PhysicsMaterial | null | Bounciness, friction |

**Signal OUT:**
- "BallKicked" → ball was hit
- "BallGoal" → ball reached goal zone

---

### UWTDLane

Tower Defense lane path for enemies.

**Class Path:** `/Script/UWObjects.UWTDLane`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `Waypoints` | Array | [] | Enemy path waypoints |
| `LaneID` | Name | "Lane" | Identifier |

---

### UWTowerBase

Tower Defense tower placement spot.

**Class Path:** `/Script/UWObjects.UWTowerBase`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `TowerSlotID` | Name | "Tower" | Identifier |
| `bOccupied` | Bool | false | Tower already placed? |

---

### UWPatrolPath

AI patrol waypoint system.

**Class Path:** `/Script/UWObjects.UWPatrolPath`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `Waypoints` | Array | [] | Patrol route |
| `PathID` | Name | "Patrol" | Identifier for AI |
| `bLoopPath` | Bool | true | Return to start or one-way? |

---

### UWMusicPlayer

In-world music player.

**Class Path:** `/Script/UWObjects.UWMusicPlayer`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `MusicTrack` | SoundWave | null | Audio to play |
| `bAutoPlay` | Bool | false | Start on begin play? |
| `Volume` | Float | 1.0 | Volume level (0-1) |

---

### UWBoostPickup

Speed/stat-boosting pickup.

**Class Path:** `/Script/UWObjects.UWBoostPickup`

**Key Properties:**

| Property | Type | Default | Notes |
|----------|------|---------|-------|
| `BoostType` | Enum | Speed | Speed / Damage / Defense / All |
| `BoostMultiplier` | Float | 1.5 | Stat multiplier |
| `BoostDuration` | Float | 10 | Seconds active |

---

## Signal Protocol Summary

All signals follow this structure:

```cpp
struct FUWSignalPayload
{
    FName SignalName;               // "Activated", etc.
    float Value = 0.0f;            // Numeric data
    FVector Location;              // Where it happened
    AActor* RelatedActor;          // Who caused it
    bool bBoolValue;               // On/off state
    FGameplayTagContainer Tags;    // State tags
    TMap<FName, float> CustomFloats;
    TMap<FName, FString> CustomStrings;
};
```

## Wiring Best Practices

1. **Max Depth = 64:** Don't chain more than 64 signal hops
2. **Avoid Loops:** Prevent signals from circling back (infinite loop)
3. **Clear Names:** Use descriptive actor names (Switch_1, Door_Main, Counter_Pickups)
4. **Test in PIE:** Verify all connections work before shipping
5. **Use Logic Gates:** Simplify complex conditions with AND/OR gates
6. **Cache Results:** Don't repeatedly query same state; use Counter for counts

## Further Reading

- **README.md** — Overview, setup, API reference
- **LUA_API.md** — Programmatic primitive control via Lua
- **TAG_TAXONOMY.md** — 2,933+ gameplay tags for classification
