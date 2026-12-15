# Headless Automation Testing — Traps and Recipes

> How the ~1,597 automation tests in this project are run on UE 5.9, and the engine behaviours that make a
> headless test lie to you. Every entry here is a trap that actually cost a debugging session:
> the symptom is what you see, the cause is verified against engine source, the fix is the line
> that makes it go away.

**Audience:** engineers and agents writing or repairing tests in `Source/UWTests` and in the
per-plugin `Private/Tests` folders.

---

## 1. Running the suite

`RunUAT RunTests` does **not** exist in UE 5.8/5.9. Drive the editor directly:

```bash
"D:/UE/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" \
  "D:/Developer/UE/NALWorlds/NALWorlds/NALWorlds.uproject" \
  -unattended -nopause -NullRHI -nosplash -nosound -stdout -FullStdOutLogOutput \
  -ExecCmds="Automation RunTests UEWorlds+UWLife+JankYard+UWTransport+UWMechanics+UWMotionCapture+UWAIEditor+UWConnect+UWVisionTagger+UWT.+UW.; Quit" \
  -TestExit="Automation Test Queue Empty" \
  -ReportExportPath="D:/Developer/UE/NALWorlds/.claude/reports/test-<tag>"
```

- Filters combine with `+`. The full suite covers all 25 runtime modules of `UEWorldsCore` + `UWCreatorToolset` + sibling NAL plugins (~1,597 tests in ~2m15s on UE 5.9).
- Results land in `<ReportExportPath>/index.json`. Read it with **`encoding='utf-8-sig'`**;
  the BOM breaks a plain `json.load`.
- **UE 5.9 clean exit:** Unlike UE 5.8, UE 5.9 exits cleanly with `ExitCode=0` after `-TestExit`
  (still keep a timeout + `taskkill /F /IM UnrealEditor-Cmd.exe /T` safety guard in CI scripts).
- **Local Windows builds:** Always pass **`-NoUBA`** to `D:/UE/UE_5.9/Engine/Build/BatchFiles/Build.bat`
  to avoid local Unreal Build Accelerator linker deadlocks.
- **Cross-platform E2E SHA-256:** `UWBuildWorldHelpers.cpp` uses a portable RFC 6234 SHA-256
  implementation (zero `Bcrypt.lib` / Windows-only dependency).
- Build log output may contain MSVC diagnostics in the OS codepage; filter with `tr -d '\r' | grep -a`
  or PowerShell `Select-String`.

---

## 2. A `CreateWorld` world is not a world actors can live in

`UWorld::CreateWorld(EWorldType::Game, false, FName(...))` gives you a world object, not a
running game. Three separate things are missing, and each fails **silently**.

### 2.1 `Execute_*` interface calls are dropped on the floor

**Symptom.** Every `IUWDamageable::Execute_ApplyDamage` returns `0`, every
`IUWTeamMember::Execute_GetTeamId` returns `0`, `AcquireTarget()` always returns `nullptr`.
Only the assertions that expect *nothing to happen* pass. (This is exactly how 12 of the
`UW.Defense` tests failed: the production code was correct the whole time.)

**Cause.** `AActor::ProcessEvent` (`Engine/Private/Actor.cpp:1513`):

```cpp
if( ((MyWorld && (MyWorld->AreActorsInitialized() || bAllowScriptExecution))
     || HasAnyFlags(RF_ClassDefaultObject)) && !IsGarbageCollecting() )
{
    Super::ProcessEvent(Function, Parameters);
}
```

`CreateWorld` leaves `bActorsInitialized == false`, so the call is never dispatched — and the
generated `Execute_` wrapper simply returns its **zero-initialised parameter struct**. No log,
no ensure. A dropped `BlueprintNativeEvent` looks identical to one that returned 0/false/null.

**Fix — one line in `BeforeEach`:**

```cpp
TestWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("MyTestWorld")));
TestWorld->InitializeActorsForPlay(FURL());   // enables actor script execution
```

`FURL` comes with `Engine/World.h`. Every JankYard spec has always done this; the Defense specs
had not. If a spec calls any `Execute_*`, or anything that does (a component reading its owner's
team through an interface), it needs this line.

### 2.2 A bare `AActor` has no root component, so it has no location

**Symptom.** `GetActorLocation()` returns the origin for every test double, so distance checks
compare 0 against 0: "outside the radius" and "the farther of two enemies" assert against a
world where everything stands in the same spot.

**Cause.** `AActor::PostSpawnInitialize` applies the spawn transform only when there is a scene
root. Without one, `SpawnActor`'s location argument is discarded.

**Fix.** Give every spatial test double a root in its constructor:

```cpp
ATestDamageableActor()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
```

Then assert it once, in a fixture test, instead of trusting it (see `UWLaneTowerTests.spec.cpp`,
`Describe("the fixture itself")`).

### 2.3 Timers never fire

**Symptom.** `SetTimer(..., 1.0f, false)` plus a `TimerManager.Tick(1.1f)` does nothing.

**Cause.** A fresh world's `FTimerManager` has never been ticked, so `SetTimer` parks the handle
in `PendingTimerSet`. The first `Tick` only promotes it to the active list, and a second `Tick`
inside the same engine frame is refused by `HasBeenTickedThisFrame()`.

**Fix.** Pump the frame counter between the two ticks:

```cpp
static void PumpTimer(UWorld* World, float DeltaSeconds)
{
    FTimerManager& TM = World->GetTimerManager();
    TM.Tick(0.0f);      // promotes PendingTimerSet
    ++GFrameCounter;    // HasBeenTickedThisFrame() is per frame, not per call
    TM.Tick(DeltaSeconds);
}
```

### 2.4 Other `CreateWorld` gaps

- **`BeginPlay` does not run for an actor you spawn.** `InitializeActorsForPlay` routes it for
  actors already in the level, and a world that has begun play routes it on spawn — a test world
  has done neither. Call `Actor->DispatchBeginPlay()` yourself, per actor, right after spawning;
  anything a class sets up there (registering with a subsystem, seeding health, binding
  delegates) is simply absent otherwise.
- Component ticks never run. Call the component's method directly, or expose a probe subclass:
  `struct UUWDialogueComponentProbe : UUWDialogueComponent { void Step(float Dt) { TickComponent(Dt, LEVELTICK_All, nullptr); } };`
- A `APlayerController` spawned into the world must be registered: `TestWorld->AddController(PC)`.
- Actors *do* keep `ROLE_Authority` (`NM_Standalone`), so server-authoritative branches run.
  This was suspected as a cause of the Defense failures and is false — assert it in a fixture
  test rather than arguing about it.

---

## 3. Gameplay tags

**An unregistered tag is returned EMPTY**, not invalid-but-named
(`GameplayTagsManager.cpp:2421` fires one `ensureAlways` per name and hands back
`FGameplayTag()`). Three consequences that turn a test green while it measures nothing:

- `FGameplayTagContainer::AddTag` **drops** an invalid tag, so a "required tags" container ends
  up empty — and an empty required-tag container **matches everything**. A bad tag does not
  fail a filter, it disables the filter.
- Two empty tags compare equal, so "the rule that matched is the Sitter rule" passes when
  nothing matched at all.
- `RequestGameplayTag(name, /*ErrorIfNotFound=*/false)` is the usual way this gets in.

**Fix.** Declare the tags a spec needs with `UE_DEFINE_GAMEPLAY_TAG_STATIC` (file-local) or an
`UE_DECLARE_GAMEPLAY_TAG_EXTERN` / `UE_DEFINE_GAMEPLAY_TAG` pair when two specs share them —
see `UWTests/Private/AI/UWAITestTags.h`, `UWTests/Private/Core/ContentSelectorTests.cpp`. Then
add one test that asserts each fixture tag resolves, so the fixture cannot rot quietly:

```cpp
TestTrue(TEXT("tag is registered"), TAG_UWTest_Role_Sitter.GetTag().IsValid());
```

`UWTests` is a `DeveloperTool` module, so test-only tags there never reach a shipped build.

---

## 4. Subsystems

| Kind | Outer / lifetime | Recipe |
|---|---|---|
| `UGameInstanceSubsystem` | declares `ClassWithin = UGameInstance`; `NewObject<T>()` into the transient package ensures | `NewObject<T>(UWTest::NewTestGameInstance())` — `UWTests/Private/Helpers/UWTestHelpers.h` |
| `UWorldSubsystem` | `ClassWithin = World` | `NewObject<T>(TestWorld)` |
| `UEngineSubsystem` | **one instance per process** — state leaks between tests, and automation runs tests alphabetically | restore it before returning: `Orch->RegisterDefaultStages()` after any `ResetStages()` |

Do not call `UGameInstance::Init()` in a test: it wants a `LocalPlayer` and a full engine world
context that headless automation does not have.

---

## 5. Compiling the tests

- **`FRotator` components are `double` in UE5.** `TestEqual(TEXT("yaw"), R.Yaw, 90.0f, 0.01f)`
  is ambiguous (C2666). Use double literals: `TestEqual(TEXT("yaw"), R.Yaw, 90.0, 0.01)`.
- **`BlueprintAssignable` delegates are dynamic multicast** — `AddDynamic` on a `UFUNCTION`,
  never `AddLambda`. When a test only needs the *effect* of an event, assert the effect
  (`TestFalse(TEXT("destroyed"), IsValid(Tower))`) instead of binding at all.
- **UHT parses source text**, so a `UCLASS` produced by a macro is invisible to it.
- **UBT does not auto-detect new source files.** Touch the module's `.Build.cs` after adding
  one, or it silently is not compiled — and a test that is not compiled is a test that passes.
- `EAutomationTestFlags_ApplicationContextMask` (underscore) is the UE 5.7+ spelling.

---

## 6. Never hardcode a path in a test

`UWCoopReplicationTest.cpp` carried `TEXT("B:\\Developer\\UE\\NALWorlds\\artifacts\\e2e\\world.uwld")`
from a drive layout the project has not used for months; the test could only fail. Resolve, in
the same order as whichever test *writes* the artifact:

```cpp
FString OutPath;
FParse::Value(FCommandLine::Get(), TEXT("E2EOut="), OutPath);
if (OutPath.IsEmpty()) { OutPath = FPlatformMisc::GetEnvironmentVariable(TEXT("UW_E2E_OUT")); }
if (OutPath.IsEmpty())
{
    OutPath = FPaths::ConvertRelativePathToFull(
        FPaths::Combine(FPaths::ProjectDir(), TEXT("../artifacts/e2e")));
}
```

---

## 7. Negative controls

A green test proves nothing until you have seen it go red. Before declaring a suite done, break
the production line it covers on purpose, run the filter, and check that **exactly** the expected
tests fail — then restore. Four such controls were run on the dialogue work (4/4, 1/1, 1/1, 9/9
tests failing exactly as predicted), and they are the reason the `StableSort` defect below was
believed rather than argued about.

Defects this practice has caught in production code, all of which had "passing" tests around them:

| Defect | File | Why the tests missed it |
|---|---|---|
| `TArray::Sort` is an unstable introsort | `UWDialogueComponent` response ordering | equal `SortPriority` is the normal case, and the function runs twice per choice |
| `AUWSwitch::ReceiveSignal` had no default branch | `UWObjects/Private/Objects/UWSwitch.cpp` | the three named signals it handled are emitted by **no** primitive, so `Counter → Switch` was dead while the docs specified "any → Toggle" |
| `StartDialogueWithTree` required `SelectBestTree() != nullptr` | `UWDialogueComponent.cpp` | the header says selection is bypassed; the one existing test happened to use an NPC that *did* carry an available tree |
| `UUWAmbientRuleSet` role filter inverted | `UWAI/Private/AI/UWAmbientRuleSet.cpp` | empty fixture tags (see §3) disabled the filter entirely |
| `AUWMinion::SelectTarget` returned a dead/destroyed sticky target | `UWGameplay/Private/MOBA/UWMinion.cpp` | the function had no tests at all; `Destroy()` does not clear the `UPROPERTY`, so the bug is invisible until the next GC |
| `AUWDayNightCycle::GetSunFactor` opened with `if (IsNight()) return 0` | `UWEnvironment/Private/Environment/UWDayNightCycle.cpp` | the dawn/dusk bands straddle sunrise and sunset, so half of each band is "night" — the sun popped on at half strength and snapped off again, twice a day, in every level |
| `AUWDayNightCycle::Tick` wrapped the clock with one `-= 1.0f` | same file | a step larger than a whole day (a hitch, a load, a large `TimeScale`) leaves the value >= 1.0 for ever, which pins `IsNight()` true and the sun never rises again |

One more trap, from the same spec: **a function that does not store its own answer.**
`SelectTarget` is called as `CurrentTarget = SelectTarget()` by `Tick`, and its "stick to the
last target" branch reads that member. Calling it twice directly from a test leaves
`CurrentTarget` null, so the sticky branch is never exercised and the test passes while
measuring nothing. Establish the state the way production does — here, `Me->Tick(0.016f)` —
rather than by calling the function under test twice.
