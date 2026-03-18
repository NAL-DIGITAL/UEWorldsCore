# Domain: Puzzle — Puzzle Mechanics Tags [NEW]

> **Status:** PLANNED — Critical gap. Genre.Adventure.Puzzle exists but zero mechanic tags.
> **Proposed header:** `UWPuzzleTags.h` (~25 tags)
>
> Needed for: puzzle games (Portal, The Witness, Zelda dungeons).

---

## Puzzle.Type
```
UW.Puzzle.Type
  Logic | Pattern | Sequence | Physics | Cipher | Maze | Riddle | Environmental
  Mechanical | Musical | Memory | Spatial | Color | Pressure | Timing | Assembly
```

## Puzzle.State
```
UW.Puzzle.State
  Unseen | Discovered | InProgress | Solved | Failed | Reset | Locked
```

## Puzzle.Hint
```
UW.Puzzle.Hint
  None | Subtle | Moderate | Obvious | Solution
```

## Puzzle.Difficulty
```
UW.Puzzle.Difficulty
  Tutorial | Easy | Medium | Hard | Expert | Diabolical
```

---

## Cross-References

| Related Domain | Tags |
|---------------|------|
| Signal | `Signal.Puzzle.*` (PuzzleStarted, PuzzleCompleted, etc.) |
| Action | `Action.Puzzle.*` (Examine, RotatePiece, etc.) |
| Affordance | `Affordance.Puzzle.*` (RotateWith, ConnectTo, etc.) |
| Quest | `Quest.Type.Puzzle`, `Quest.Objective.Solve` |
| Logic | `Logic.Gate.*`, `Logic.Condition.*` |
| Objects | Primitives: Switch, PressurePlate, LogicGate, Counter |
