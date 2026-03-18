# Domain: GameMode — Game Mode Configuration

> Team structures, win conditions, respawn rules, and progression types.
>
> **Header:** `Public/Core/UWGameModeTags.h` (~30 tags)

---

## GameMode.TeamStructure
```
UW.GameMode.TeamStructure
  FFA | Teams | Coop | Solo | Asymmetric
```

## GameMode.WinCondition
```
UW.GameMode.WinCondition
  Score | Elimination | Survival | Objective | Time | Race | Capture | Extraction
  KingOfHill | Payload | BattleRoyale | Domination | CTF
```

## GameMode.Respawn
```
UW.GameMode.Respawn
  None | Instant | Delayed | Wave | Revive | Checkpoint
```

## GameMode.Progression
```
UW.GameMode.Progression
  Linear | OpenWorld | Procedural | Roguelike | Sandbox | Narrative
```

---

## [PLANNED] Expansions

### GameMode.WinCondition (new)
```
  Puzzle | Diplomacy | Economic | Survival.Time | Exploration.Complete
  Collection.All | Photography | Building.Best
```

### GameMode.TeamStructure (new)
```
  Horde | 1vAll | Rotating | Draft
```
