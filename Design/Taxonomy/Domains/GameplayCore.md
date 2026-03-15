# Domain: Gameplay Core — Scoring, Equipment, Damage, Teams

> Core gameplay tags that don't fall under the 5 formal axes but are used across all systems.
>
> **Header:** `Public/Core/UWGameplayTags.h` (non-State sections, ~142 tags)

---

## Score
```
UW.Score
  Kill | Assist | Death | Suicide | Teamkill | Headshot | MultiKill | KillStreak | FirstBlood
  ObjectiveCapture | ObjectiveDefend | FlagCapture | FlagReturn | Objective | Custom
  Domination | Revenge | Savior | Shutdown | Comeback | Ace | ClutchWin | LongestKillStreak
```

## Context.Kill
```
UW.Context.Kill
  Headshot | Teamkill | FirstBlood | Revenge | Backstab | MidAir | Melee | Explosive
  Environmental | LongRange | NoScope | Collateral | Wallbang | WhileBlind | FinalBlow | Execution
```

## Slot
```
UW.Slot
  MainHand | OffHand | TwoHanded | Head | Face | Neck | Shoulders | Chest | Back
  Arms | Hands | Waist | Legs | Feet | Ring1 | Ring2 | Accessory1 | Accessory2
  Ammo | Mount | Companion

UW.Slot.Cosmetic
  Hat | Cape | Emote | Trail
```

## Damage
```
UW.Damage
  Fire | Ice | Lightning | Poison | Bleed | Holy | Dark | Arcane | Nature | Psychic | Sonic
  Fall | Drowning | Suffocation | Radiation | Explosive | Energy | True

UW.Damage.Physical
  Slash | Pierce | Blunt

UW.Damage.Environment
  Lava | Spike | Crush | Void
```

## Modifier.Op
```
UW.Modifier.Op
  Additive | Multiplicative | Override | Divisive | Maximum | Minimum
```

## Modifier.Source
```
UW.Modifier.Source
  Ability | Item | Buff | Environment | Passive | Aura
```

## Team
```
UW.Team
  None | Spectator | Team1 | Team2 | Team3 | Team4 | FFA | Neutral | Hostile | Friendly
```

## Input.Action
```
UW.Input.Action
  Move | Look | Jump | Crouch | Sprint | Interact | PrimaryFire | SecondaryFire | Reload | Aim
  Ability1 | Ability2 | Ability3 | Ability4 | Ultimate | UseItem | DropItem
  ToggleMap | ToggleInventory | Emote | Ping | Chat
```
