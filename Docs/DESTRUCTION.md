# Destruction Architecture

> Destructible levels in NALWorlds (UE 5.9). How walls get walkable holes, how buildings
> collapse, the taxonomy that classifies it, and the networking model that ties it together.

**Audience:** engineers, other agents, and designers wiring destruction into worlds.
**Status (2026-06-27):** taxonomy + two runtime actors implemented, build green, 7/7 automated tests pass.

---

## 1. Design philosophy — determinism over fidelity

NALWorlds is **server-authoritative multiplayer + UGC**. That single fact drives every choice here:
the network/determinism axis matters more than visual fidelity, because creators are untrusted and
clients can't be allowed to disagree about gameplay-relevant state.

The industry-wide meta-pattern (The Finals, R6 Siege, Battlefield) is the rule we follow:

> A small set of **server-authoritative, deterministic gameplay state** + a large set of
> **client-side cosmetic** debris. **Nobody networks raw physics.**

So we **replicate the CAUSE (the breach point / the damage event), never the RESULT (geometry/debris).**
Each client reproduces the geometry or simulation locally. One networking model serves both features.

For the full landscape of 8 destruction tech families (Chaos, voxel, swap-mesh, boolean, Nanite,
hybrid LOD, Blast, server-sim) and why we chose what we chose, see the research note referenced at the
bottom. This doc covers **what is built**.

---

## 2. The three-axis taxonomy

Destruction is classified on NALWorlds' standard three axes (what IS / what HAS / what CAN DO).
Tags are declared in `UWTaxonomy/Public/Taxonomy/UWTaxonomyTags.h` and defined in the matching `.cpp`.

### Affordance — *what it CAN DO* (the break pattern)
Children of `UW.Taxonomy.Function.Destructible.*`. Hierarchical, so existing `HasTag(Destructible)`
queries still match. Each pattern maps to a destruction-tech family.

| Tag | Pattern | Tech family |
|---|---|---|
| `…Destructible.Shatter` | instant shards | glass/crystal/ice |
| `…Destructible.Splinter` | breaks into planks | wood (Chaos planar) |
| `…Destructible.Crumble` | rubble + dust | stone/concrete (Chaos Voronoi) |
| `…Destructible.Dent` | deforms, rarely vanishes | metal (state swap) |
| `…Destructible.Collapse` | structural fall | buildings (Chaos anchor/strain) → **`AUWCollapsibleStructure`** |
| `…Destructible.Carve` | arbitrary hole | terrain/voxel, walls → **`AUWBreachableWall`** |
| `…Destructible.StateSwap` | intact→damaged→destroyed | the cheap networked default |

### Property — *what it HAS* (durability + net significance)
Grouped under `UW.Taxonomy.Destruction.*`.

| Axis | Tags |
|---|---|
| `Destruction.Integrity.*` | `Fragile` / `Light` / `Standard` / `Reinforced` / `Indestructible` |
| `Destruction.Net.*` | `Cosmetic` (default — client-only, no replication) / `Authoritative` (opt-in — replicated state) |

> **Default to `Cosmetic`.** Reserve `Authoritative` for destruction that changes navigation or
> line-of-sight (a wall you shoot through to flank). "Few cases require real network precision."

### Material → destruction profile
`UUWDestructionProfileLibrary::GetDefaultDestructionProfile(MaterialTag)` maps a
`UW.Taxonomy.Material.*` tag to a `FUWDestructionProfile { Pattern, Integrity, NetTier }`
(R6 RealBlast "material-driven destruction" style). Defaults are all-cosmetic:

| Material | Pattern | Integrity |
|---|---|---|
| Glass / Crystal | Shatter | Fragile |
| Ice | Shatter | Light |
| Wood / Bone | Splinter | Light |
| Stone | Crumble | Reinforced |
| Metal | Dent | Reinforced |
| Fabric | StateSwap | Fragile |
| *(unknown)* | StateSwap | Standard |

Files: `UWTaxonomy/Public|Private/Taxonomy/UWDestructionProfile.{h,cpp}`.

---

## 3. Feature A — Walkable holes: `AUWBreachableWall`

A wall the player shoots to punch a **walkable** hole, at runtime, via Geometry Script mesh booleans.
Files: `UWObjects/Public|Private/Objects/UWBreachableWall.{h,cpp}`.

### The mental model: a hole is THREE surfaces, not one
This is the single most important thing to understand. A `Breach()` call rebuilds all three:

| Surface | Rebuilt by | Why it matters |
|---|---|---|
| **Render** | `UDynamicMeshComponent::NotifyMeshUpdated()` | what you see |
| **Collision** | `UpdateCollision()` (complex-as-simple, **async cook**) | what the player capsule / bullets pass through |
| **Navmesh** | `FNavigationSystem::UpdateComponentData()` | what AI can path through |

Demos that "look done" usually only do Render. Gameplay dies on Collision and Navmesh.

### "Walkable, not a window"
A hole floating at chest height is a *window* — neither the player nor AI can step over its lower lip
(UE `MaxStepHeight` ≈ 45 cm). So `Breach()` **line-traces straight down** from the impact to find the
floor and stretches the cutter box down to it (falling back to the wall's bounds-bottom if no floor is
hit). The cutter is a **box from impact down to floor**, never a sphere at the impact point.

### How `Breach()` works
1. Down-trace from impact → floor Z (fallback: bounds-bottom).
2. Build a box cutter: width `2·Radius` along the wall, height impact→floor, depth `WallPunchDepth`
   oriented by the (flattened) impact normal so it punches fully through.
3. `ApplyMeshBoolean(Subtract)` the cutter from the wall's `UDynamicMesh`.
4. Rebuild the three surfaces (render, async collision, navmesh).
5. `SendSignal("Breached")` to connected primitives (open a gate, trip an alarm, …).

### Networking (cosmetic, deterministic-event)
`IUWDamageable::ApplyDamage` runs on the **server only** (`HasAuthority` gate), derives a radius from
`BaseDamage`, and fans the **cause** out via `Multicast_Breach(point, normal, radius)`. Every client +
the server then run the identical `Breach()` locally. Geometry is **never replicated**.

### Key properties
| Property | Default | Meaning |
|---|---|---|
| `SourceMesh` | — | authored wall art, copied into the dynamic mesh on BeginPlay |
| `MinBreachRadius` / `MaxBreachRadius` | 50 / 250 | clamp on hole size |
| `DamageToRadiusScale` | 0.5 | `radius = clamp(BaseDamage × scale, Min, Max)` |
| `WallPunchDepth` | 200 | cutter depth through the wall (must exceed wall thickness) |

### Setup checklist — "shoot a wall, leave a working hole"
1. Place an `AUWBreachableWall`; set **`SourceMesh`** to a wall static mesh.
2. ⚠️ On that mesh asset: enable **Allow CPUAccess = true** (runtime copy uses the RenderData LOD; without
   CPUAccess the copy fails in a packaged build — a Warning is logged).
3. Give the player a `UWWeaponComponent` weapon (any `AUWCharacter` has one). Its hitscan populates
   `HitLocation`/`HitNormal` → `ApplyDamage` → breach. **No extra wiring needed.**
4. Player passability works out of the box (collision is rebuilt). For **AI** to path through, also set
   Project Settings → Navigation Mesh → **RuntimeGeneration = Dynamic** + add **Navigation Invokers**
   (or a `NavLinkProxy` across the breach). `MGDynamicNavigation` (AKKAYA) is the runtime-rebuild plugin.

---

## 4. Feature B — Building collapse: `AUWCollapsibleStructure`

A building that stays standing until a support fails, then collapses under Chaos physics.
Files: `UWObjects/Public|Private/Objects/UWCollapsibleStructure.{h,cpp}`.

### Anchored-until-strained model
The building is a fractured **Geometry Collection** asset (assigned to the `Structure` component's
`RestCollection` per-instance). Its base clusters are **anchored** so it rests motionless. On collapse:
`RemoveAllAnchors()` releases it, then `ApplyExternalStrain()` breaks clusters near the failure point so
they fall under gravity.

### Structural integrity is FAKED through the Signal System
**Chaos has no load-bearing knowledge** — it does not know pillar X holds up roof Y. It propagates
*damage strain* along its connection graph, not *static load*. So we model structural integrity with
signals:

```
AUWDestructibleObject (pillar)  --"Destroyed" signal-->  AUWCollapsibleStructure
                                                          ReceiveSignal() → TriggerCollapse()
```

Wire a support primitive into the structure's `ConnectedPrimitives`. When it emits `"Destroyed"` (or
`"Breached"`), the structure receives it and collapses at the reported location. The gameplay loop
"shoot out the support → building comes down" works entirely via existing signal wiring — no custom
load graph.

### Networking (cosmetic)
Server-authoritative (`HasAuthority` gate, one-shot via replicated `bCollapsed`). Server triggers →
`Multicast_Collapse` re-applies the strain on every client → each re-simulates locally. **Debris
positions diverge between clients — accepted, it's cosmetic.** Late-joiners get `bCollapsed` via OnRep
and collapse to an inert state so the building isn't seen standing.

### Setup checklist
1. Fracture a building mesh in **Fracture Mode** → Geometry Collection asset (cluster floors/sections).
2. Anchor the base clusters; tune per-cluster damage thresholds.
3. Place an `AUWCollapsibleStructure`; assign the asset to `Structure`'s `RestCollection`.
4. Connect the support primitive(s) (pillars as `AUWDestructibleObject`) to the structure.
5. Asset-side perf (config, not code): cap ~200 awake bodies, convex-hull fragment collision,
   mass-based debris fade, generation-2 cluster cap. Use **Chaos Cache** for canned/UGC-preset collapses.

---

## 5. Networking model (shared by both features)

```
                 server (authority)                         every client + server
shot / support ──► ApplyDamage / ReceiveSignal ──► NetMulticast ──► reproduce locally
                   (decides + derives params)      (the CAUSE)       (boolean / strain)
```

- Replicate the **cause** (breach point, damage event), not the **result** (geometry, debris).
- Server is authoritative over *whether* it happens and the *parameters*.
- Clients reproduce deterministically (boolean) or cosmetically (Chaos debris may diverge — fine).
- Build the event-bus pattern once; it serves breaches **and** collapses.

**UGC threat model:** no shipped destruction case study handles *untrusted authors*. A malicious
Geometry Collection could spawn thousands of awake bodies and DoS the server-sim. Validate
**fragment-count caps server-side** at publish time (analogous to the pak native-code detection in the
worlds-service publish pipeline).

---

## 6. Tests

`UWTests/Private/Objects/BreachableWallTests.cpp` + `CollapsibleStructureTests.cpp` — **7/7 pass** headless.

```bash
UnrealEditor-Cmd <uproject> \
  -ExecCmds="Automation RunTests UEWorlds.Objects.BreachableWall+UEWorlds.Objects.CollapsibleStructure" \
  -TestExit="Automation Test Queue Empty" -unattended -nullrhi -nosplash
```

| Test | Verifies |
|---|---|
| `BreachableWall.HoleIsPassable` | solid wall blocks → after Breach, centre ray **misses** (passable), side + above still **hit** (remaining wall keeps collision) |
| `BreachableWall.DamageRadiusBreaches` | 200 dmg → radius 100; wider hole (Y=80 passable, Y=150 solid) |
| `CollapsibleStructure.SupportDestroyedCollapses` | `"Destroyed"`/`"Breached"` signal → `bCollapsed` true (structural-integrity-via-signals) |
| `CollapsibleStructure.IgnoresUnrelatedSignals` | an unrelated signal does **not** collapse it |
| `CollapsibleStructure.OneShotAndPhysicsSafe` | one-shot guard; strain/anchor calls crash-safe with no asset |

**Test gotchas (documented so the next agent doesn't relearn them):**
- **`FRay3d`** is a global Core type (`#include "Math/Ray.h"`), **not** in `UE::Geometry`.
- Breach holes are tested as **geometry** via `FDynamicMeshAABBTree3::FindNearestHitTriangle` (the cut
  triangles ARE the complex collision), avoiding non-deterministic async physics cooks headless.
- **Authority headless:** a *replicated* actor (`bReplicates=true`) spawned via `SpawnActor` in a bare
  `CreateWorld` is demoted to non-authority → `HasAuthority()`-gated code can't be observed. Use
  **`NewObject<T>(World)`** (keeps the AActor ctor default `Role=ROLE_Authority`, no spawn demotion) and
  assert `HasAuthority()` as a precondition. (Project convention, per `UWConditionTests.spec.cpp`:
  host authority-gated logic on a plain non-replicated `AActor`, or use `NewObject`.)

---

## 7. What's NOT done (honest limitations / roadmap)

- **Chaos simulation is not unit-tested** — fragments actually falling needs a real GeometryCollection
  asset + a ticking solver (PIE/manual). Unit tests cover our logic + crash-safety, not the physics sim.
- **PIE end-to-end** for both features (real wall mesh + CPUAccess; real fractured building + anchors;
  navmesh-through-the-hole with RuntimeGeneration=Dynamic) is the next verification gate.
- **Radius-scoped strain** in `ApplyCollapsePhysics` is applied broadly (`INDEX_NONE`) for the MVP; mapping
  a destroyed support to specific cluster item indices is a refinement. If `INDEX_NONE` radial strain ever
  no-ops, the one-line fallback is `Structure->CrumbleActiveClusters()`.
- **Voxel carving** (terrain craters/tunnels via the dormant VoxelPlugin) and **Geometry Script boolean
  cuts for dismemberment** are unbuilt families from the research.

---

## 8. File & code map

| Concern | Path |
|---|---|
| Destruction tags (3 axes) | `UWTaxonomy/.../Taxonomy/UWTaxonomyTags.{h,cpp}` |
| Material → profile | `UWTaxonomy/.../Taxonomy/UWDestructionProfile.{h,cpp}` |
| Walkable holes | `UWObjects/.../Objects/UWBreachableWall.{h,cpp}` |
| Building collapse | `UWObjects/.../Objects/UWCollapsibleStructure.{h,cpp}` |
| Health-based swap-mesh destructible (pre-existing) | `UWObjects/.../Objects/UWDestructibleObject.{h,cpp}` |
| Damage pipeline (how damage reaches a wall) | `UWCombat/.../Combat/UWWeaponComponent.cpp` (`ApplyDamageToHitActor`) |
| Tests | `UWTests/Private/Objects/{BreachableWall,CollapsibleStructure}Tests.cpp` |
| Module deps | `UWObjects.Build.cs` (GeometryFramework, GeometryScriptingCore, FieldSystemEngine) |

**Research background:** the 8-family landscape, perf budgets, and ready-made-plugin survey live in the
team's destruction research note (Chaos vs voxel vs swap-mesh vs boolean vs Nanite vs hybrid vs Blast vs
server-sim; The Finals "Engineering Mayhem" GDC talk is the closest shipped analogue to our problem).
