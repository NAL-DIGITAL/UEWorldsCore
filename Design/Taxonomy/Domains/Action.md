# Domain: Action — NPC/Player Action Classification

> Classifies what an NPC or player is currently doing.
>
> **Header:** `Public/AI/UWActionTags.h` (~87 tags)

---

## Action.Combat
```
UW.Action.Combat
  Defend | Block | Dodge | Parry | Flank | Suppress | Retreat | Advance | TakeCover
  ThrowGrenade | SetTrap | Reload | SwapWeapon | UseAbility | HealSelf | HealAlly | Revive
  CallReinforcements | Ambush | Charge | Snipe | Execute

UW.Action.Combat.Attack
  Melee | Ranged | Area
```

## Action.Social
```
UW.Action.Social
  Greet | Talk | Trade | Gift | Barter | Compliment | Insult | Threaten | Persuade | Deceive
  Beg | Dismiss | Follow | Lead | Emote | Wave | Bow | Dance | Laugh | Cry
```

## Action.Movement
```
UW.Action.Movement
  MoveTo | Patrol | Flee | Follow | Wander | Sprint | Sneak | Climb | Swim | Jump
  Teleport | Mount | Dismount | PathfindTo | StopMoving
```

## Action.Interaction
```
UW.Action.Interaction
  PickUp | Drop | Use | Open | Close | Activate | Examine | Loot | Craft | Cook | Build | Repair | Harvest | Mine | Fish
```

## Action.Self
```
UW.Action.Self
  Wait | Rest | Eat | Drink | Sleep | Meditate | Pray | Think | EquipItem | UseItem | ReadBook | PlayInstrument
```

---

## [PLANNED] Expansions

### Action.Vehicle (new)
```
  Drive | Steer | Accelerate | Brake | Drift | Boost | Ram | Eject | Repair
  Refuel | ToggleLights | ToggleWeapons
```

### Action.Stealth (new)
```
  Hide | Sneak | Distract | Disguise | Eavesdrop | Pickpocket | Sabotage
  Lockpick | Knockout | HideBody
```

### Action.Puzzle (new)
```
  Examine | Manipulate | RotatePiece | PlacePiece | ConnectWire | PullLever
  InputCode | AlignPattern
```
