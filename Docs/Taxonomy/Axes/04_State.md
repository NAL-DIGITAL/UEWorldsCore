# Axis 4: State — What CONDITION Is It In?

> Runtime states. Changes dynamically as gameplay unfolds.
> Unlike Taxonomy (permanent) and Property (semi-permanent), State tags are transient.
>
> **Header:** `Public/Core/UWGameplayTags.h` (State.* section, ~95 tags)

---

## State.Character
```
UW.State.Character
  Alive | Dying | Dead | Respawning | Spawning | Spectating | Incapacitated | Unconscious | Invulnerable | Intangible
```

---

## State.Movement
```
UW.State.Movement
  Idle | Walking | Running | Sprinting | Crouching | Prone | Jumping | Falling | Flying | Swimming
  Climbing | Sliding | Dodging | Dashing | Mounted | Grappling | WallRunning | Gliding | Teleporting | Ragdoll
```

---

## State.Combat
```
UW.State.Combat
  InCombat | OutOfCombat | Attacking | Blocking | Parrying | Aiming | Reloading
  Stunned | Rooted | Silenced | Disarmed | Feared | Charmed | Taunted | Knocked
  Bleeding | Burning | Poisoned | Frozen | Shielded | Stealthed | Enraged | Exhausted
```

---

## State.Primitive
```
UW.State.Primitive
  Inactive | Active | Disabled | Locked | Unlocked | Open | Closed
  Broken | Occupied | Depleted | Charging | Charged | Triggered | Cooldown
```

---

## State.Match
```
UW.State.Match
  WarmUp | Countdown | InProgress | Overtime | HalfTime | Paused | PostMatch | Ended | Abandoned
```

---

## State.World
```
UW.State.World
  Day | Night | Dawn | Dusk | Storm | Calm | Eclipse | BloodMoon
  Earthquake | Flooding | PowerOutage | Lockdown | Heatwave | Blizzard | VolcanicEruption | Plague
```

---

## State.UI
```
UW.State.UI
  InGame | Menu | Inventory | Map | Dialog | Shop | Crafting | ScoreBoard | Settings | Cutscene | Loading
```

---

## How States Interact with Other Axes

States are the **dynamic** result of gameplay events:

| Trigger | + Context | → State Change |
|---------|-----------|----------------|
| `Signal.Environment.FireStarted` | Object has `Property.Environment.Flammable` | → `State.Combat.Burning` |
| `Signal.Combat.Damage` | Damage > Health threshold | → `State.Character.Dying` |
| `Signal.Interaction.Activated` | Object is `Taxonomy.Category.Mechanical.Switch` | → `State.Primitive.Active` |
| `Signal.Environment.WeatherChanged` | Weather = Blizzard | → `State.World.Blizzard` |

This is codified in **REACTS** relations (see `Relations/Reactions.md`).

### State Machines

States often form exclusive groups (FSM):
- A character is either `Alive`, `Dying`, or `Dead` — never two at once
- A primitive is either `Active` or `Inactive`
- A match is in exactly one phase

The tag system doesn't enforce exclusivity — that's the responsibility of the owning subsystem.
But states can be **stacked** for non-exclusive groups:
- A character can be `InCombat` + `Bleeding` + `Burning` simultaneously
