# Domain: Logic — Logic & Conditional Systems

> Logic gates, signal states, conditions, triggers, and flow control.
>
> **Header:** `Public/Core/UWLogicTags.h` (~58 tags)

---

## Logic.Gate
```
UW.Logic.Gate
  AND | OR | NOT | XOR | NAND | NOR | XNOR
  FlipFlop | Latch | Counter | Timer | Comparator | Sequencer | Multiplexer | Demultiplexer
```

## Logic.Signal
```
UW.Logic.Signal
  High | Low | Pulse | Rising | Falling | Toggle
```

## Logic.Condition
```
UW.Logic.Condition
  IfTrue | IfFalse | IfEquals | IfGreater | IfLess | IfContains | IfEmpty | IfFull
  IfNear | IfFar | IfDay | IfNight | IfRaining | IfPowered | IfLocked | IfOccupied
```

## Logic.Trigger
```
UW.Logic.Trigger
  OnEnter | OnExit | OnOverlap | OnSignal | OnTimer | OnThreshold
  OnStateChange | OnDestroy | OnCreate | OnActivate | OnDeactivate
```

## Logic.Flow
```
UW.Logic.Flow
  Branch | Merge | Split | Loop | Delay | Gate | Throttle | Debounce | Queue | Stack
```
