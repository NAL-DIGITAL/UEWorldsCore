# Performance — Measured, Not Assumed

> What has actually been profiled in UEWorldsCore, the numbers, and the method. Every figure
> here comes from a repeatable automation test that logs it, so the next person can re-measure
> instead of re-arguing.

**Audience:** engineers and agents optimising runtime code in this plugin.

---

## 1. Method

Each optimisation here follows the same four steps, in order:

1. **Pin the behaviour with tests first.** An optimisation that changes results is not an
   optimisation. Both cases below were written up as behaviour specs before a line was touched —
   and in one of them (minion targeting) writing those tests found a *correctness* defect that
   had nothing to do with speed.
2. **Measure the before.** A perf test spawns a hostile-but-realistic scene, calls the function
   N times, and `UE_LOG`s ms/call. It asserts only a loose upper bound — wall clock in an
   automation run is noisy, and a tight bound would flake — so the number in the log is the
   deliverable and the assertion only catches structural regressions.
3. **Change one thing.**
4. **Measure the after, and re-run the whole suite.** If the behaviour tests still pass and the
   number moved, the change is real.

Perf tests live beside the behaviour specs they protect:

| Test | What it measures |
|---|---|
| `UW.Defense.Turret.Perf` | `UUWTurretComponent::AcquireTarget` in a 2000-actor world |
| `UEWorlds.Gameplay.MinionTargeting` → `Perf:` | `AUWMinion::SelectTarget` with 100 creeps in a 2000-actor level |
| `UW.Environment.Calendar` → `Perf:` | `UUWCalendarSubsystem::Tick` in a 2000-actor world with no day/night cycle |

Run one with `-ExecCmds="Automation RunTests UW.Defense.Turret.Perf; Quit"` and read the
`LogUWTurretPerf` / `LogUWMinionPerf` line out of the log. See
[`TESTING.md`](TESTING.md) for the full headless invocation.

---

### Hypotheses that did not survive measurement

Three per-tick world sweeps have now been measured in this codebase on the assumption that they
were expensive. The turret one was (5.9 ms/call). The minion one was 170x cheaper than predicted
(0.035 ms/call), and the calendar one is 100x below the bar it was given (0.0004 ms/tick). Both
of the latter two would have been "optimised" on reasoning alone, and the only lasting result of
the work would have been the extra state and the extra bug surface. The measurement step is not
ceremony.

## 2. Turret target acquisition — 22.7× (5.935 → 0.261 ms/call)

**Where.** `UEWorldsCore/Private/Defense/UWTurretComponent.cpp`, `AcquireTarget` and
`IsValidEnemyInRange`. Called per turret per tick whenever the turret has no sticky target it
can still shoot.

**The cost.** The candidate loop asked the expensive questions first:

```cpp
if (!Candidate->Implements<UUWDamageable>() || !Candidate->Implements<UUWTeamMember>()) continue;
const int32 TheirTeam = IUWTeamMember::Execute_GetTeamId(Candidate);   // ProcessEvent!
if (TheirTeam < 0 || TheirTeam == MyTeam) continue;
const float DistSq = FVector::DistSquared(Origin, Candidate->GetActorLocation());
if (DistSq > AcquireRadiusSq) continue;
```

`Execute_GetTeamId` is not a member read — it is a `UFunction` dispatch through
`UObject::ProcessEvent`. So every damageable actor in the level paid a full script dispatch to
be told it was 20 metres out of range.

**The change.** Reorder. Every condition is an AND, so the order is free to choose: squared
distance (a subtraction and a dot product) goes first, interface queries and the `Execute_` call
only run for actors close enough to matter. Same for `IsValidEnemyInRange`, which runs every
tick for the sticky target.

| | ms per `AcquireTarget` call, 2001 actors |
|---|---|
| before | **5.935** |
| after | **0.261** |

5.9 ms/call meant a *single* turret could not fit in a frame budget; 20 turrets were impossible.
At 0.26 ms, 20 turrets cost 5 ms — still worth a registry one day (`AcquireTarget` is documented
as swappable for an overlap-sphere variant), but no longer a structural problem.

---

## 3. Minion targeting — 17.5× (0.035 → 0.002 ms/call)

**Where.** `UWGameplay/Private/MOBA/UWMinion.cpp`, `SelectTarget`, called from `Tick` once per
minion per frame.

**The cost.** `TActorIterator<AUWMinion>` walks **every** actor in the level and type-checks each
one. The question — "which enemy creep is nearest" — involves at most a wave of creeps.

**The change.** `UUWMOBASubsystem` (a `UWorldSubsystem`, so per-world) now keeps a live-minion
registry: `AUWMinion` adds itself in `BeginPlay`, removes itself in `EndPlay`, and `SelectTarget`
sweeps that array. Weak pointers, compacted on insert, so a minion torn down with the level
cannot be handed out as a target. The `TActorIterator` stays as the fallback for a world without
the subsystem (editor preview, a stripped test world) — blind creeps would be a worse failure
than slow ones. This follows the existing `RegisterLane` / `RegisterWard` pattern in the same
subsystem rather than inventing a new one.

| | ms per `SelectTarget` call | × 100 creeps = per frame |
|---|---|---|
| before | 0.035 | **3.46 ms** |
| after | 0.002 | **0.16 ms** |

3.46 ms is ~21 % of a 16 ms frame spent deciding what 100 creeps are looking at. Note that this
was **far less dramatic than predicted** before measuring — `TActorIterator` is cheaper per actor
than it looks. That is exactly why step 2 of the method exists.

### The defect the tests found on the way

`SelectTarget`'s fallback was `return CurrentTarget;` — "stick to the last target if nothing
else is in range" — with no validity check. Destroying an actor does **not** clear `UPROPERTY`
references to it until the next GC, and `Tick` tests the result with a raw `if (CurrentTarget)`,
so a creep kept attacking a target that had died or been destroyed, and read its transform after
collection. Now the sticky branch returns `nullptr` unless the target is `IsValid()` and, for a
minion, still `bIsAlive`. Two tests pin it: *"drops a sticky target that has died"* and *"drops
a sticky target that has been destroyed"*.

---

## 4. Audit: the other per-tick world sweeps

Every `TActorIterator` reachable from a `Tick` in `UEWorldsCore`, `UWJankYard`, `UWTransport` and
`UWConnect` was checked. The rest are fine, and it is worth saying why so nobody "optimises" them
into a bug:

| Site | Verdict |
|---|---|
| JankYard brains (`UWHeroBrainComponent`, `UWWorkerBrainComponent`, `UWWaveBrainComponent`) | **Fine.** Typed `TActorIterator<AUWJankYardUnit>` and direct `GetTeamId_Implementation()` calls — no `ProcessEvent` per candidate. |
| `UWJankYardCapturePoint`, `UWJankYardBase` | **Fine.** Typed iterators over a handful of actors; the one `Execute_GetTeamId` is a single-actor check, not a loop. |
| `UWHazardVolume` | **Fine.** `bCanEverTick = false`; damage is overlap- and timer-driven. |
| `UWDirectorSubsystem`, `UWMOBASubsystem::TickJungleCamps`, `UWSurvivalGameMode`, `UWSportsGameMode` | **Fine.** Driven by timers (seconds), not frames. |
| Agent commands, HTTP routes, Lua context provider | **Fine.** One-shot request handlers; a full world sweep is the correct implementation. |
| `UUWCalendarSubsystem::Tick` | **Fine, against expectation.** It re-runs `FindDayNightCycle()` (a full `TActorIterator`) on *every* tick for as long as the level has no `AUWDayNightCycle` - which is most levels - because the "not found" path clears `bDayNightCycleSearched` again. Measured in a 2000-actor world: **0.0004 ms/tick**. A class-filtered iterator over a level's actor array is simply that cheap, so the throttle this was going to get would have bought nothing. `UW.Environment.Calendar` → `Perf:` now guards it, with the fixture asserting that the 2000 actors really exist so the measurement cannot go vacuous. |

### Existing performance infrastructure (not re-measured here)

- Actor pooling: `IUWPoolable` + `UWObjectPoolSubsystem`, CVar-toggled.
- Deferred task queue with a frame budget, and an aggregate tick subsystem.
- `UWSignificanceComponent` (SignificanceManager integration).
- Data-oriented actorless projectiles for high-density scenarios.
- `UWConnect`'s Replication Graph with camera-aware Dynamic Spatial Frequency.
