# UW Placement Rules

Tag-based `ObjectTag × SurfaceTag → Behavior` system. Answers the
question: "given an object of type X, can it be placed on a surface of
type Y, and if so, how should it snap / rotate / lock-axis?"

**Module:** `UEWorldsCore` (main module — avoids cycle with UWTaxonomy which already depends on UWCreator)
**Settings file:** `Config/DefaultUWPlacement.ini`
**UE settings UI:** Project Settings → UWWorlds → Placement Rules

## Why

- **AI Editor / Lua** queries rules to decide where to spawn LLM-suggested objects
- **Manual creator mode** (UWCreator + UUWPlacementComponent) reads rules to snap ghost previews
- **World validator** can reject worlds where objects violate rules

## Concepts

A **rule set** matches against:
- `ApplicableObjects` — set of object tags the rule applies to
- `AllowedSurfaces` — set of surface tags the rule allows placement on

For each `ObjectTag × SurfaceTag` pair, the cache picks the rule set
with the highest `Priority` and stores its behavior flags:

| Flag | Effect |
|------|--------|
| `bCanMove` | User can drag this object while interacting |
| `bCanRotate` | User can yaw-rotate while placed |
| `bInvertRotation` | Y-axis inverted (e.g. ceiling lamps face down) |
| `bKeepZ` | Lock Z to surface normal projection (no floating offset) |
| `bAttachToSocket` | Attach to named socket on surface mesh |
| `bSnapToSurface` | Auto-orient to surface normal |

## Hierarchical Matching

Tag matching is **hierarchy-aware** via `FGameplayTagContainer::HasTag()`.
A rule on `UW.Taxonomy.Category.Furniture` automatically matches its
descendants `Furniture.Chair`, `Furniture.Table`, etc. Use
`HasTagExact()` semantics by writing the leaf tag directly.

## C++ Example

```cpp
const UUWPlacementRules* Rules = UUWPlacementRules::Get();

const FGameplayTag ChairTag  = UWTags::Taxonomy_Category_Furniture_Chair;
const FGameplayTag FloorTag  = UWTags::Taxonomy_Category_Structure_Floor;

FUWPlacementBehavior Behavior;
if (Rules->GetBehavior(ChairTag, FloorTag, Behavior))
{
    if (Behavior.bSnapToSurface) { /* orient to floor normal */ }
}

TArray<FGameplayTag> Surfaces;
Rules->GetValidSurfacesForObject(ChairTag, Surfaces);
// → [Structure.Floor]
```

## Blueprint Example

All accessors are `UFUNCTION(BlueprintCallable)`:
- `Can Move (ObjectTag, SurfaceTag) → bool`
- `Should Snap To Surface (ObjectTag, SurfaceTag) → bool`
- `Get Behavior (ObjectTag, SurfaceTag) → bool, FUWPlacementBehavior`
- `Get Valid Surfaces For Object (ObjectTag) → bool, TArray<FGameplayTag>`

## INI Format

Rules are stored as `+RuleSets=(...)` in `DefaultUWPlacement.ini`
under section `[/Script/UEWorldsCore.UWPlacementRules]`. See the
shipped file for examples covering chairs/tables/beds on floors,
windows on walls, and chandeliers on ceilings.

## Cache Lifecycle

Cache is built on `PostInitProperties` and rebuilt on `PostEditChangeProperty`
(editor only). Cache hit is `O(1)` via `TMap<FName, FUWPlacementBehavior>`
keyed on `"ObjectTagString:SurfaceTagString"`.

## Integration Points

| Caller | Use |
|--------|-----|
| `UUWPlacementComponent` (UWCreator) | Reads rules each frame during ghost drag |
| `UWLuaState::can_place(obj_tag, surface_tag)` (future) | Lua query API |
| `UWLuaContextProvider` | Inject rules into LLM context |
| World validator | Reject illegal world documents |

## Migration Notes

Ported from `TalentCore/Settings/TCObjectBehaviourRules` with these changes:
- `UTCObjectBehaviourRules` → `UUWPlacementRules`
- `FTCObjectSurfaceBehavior` → `FUWPlacementBehavior`
- `FTCMovementRuleSet` → `FUWPlacementRuleSet`
- `FTCObjectBehaviorRules` → `FUWPlacementRule`
- Config section `[/Script/TalentCore.TCSceneObjectRules]` → `[/Script/UEWorldsCore.UWPlacementRules]`
- Lives in UEWorldsCore main module (not UWTaxonomy) to avoid pre-existing UWTaxonomy ↔ UWCreator cycle
- Settings category: `Game / Scene Object Rules` → `UWWorlds / Placement Rules`
- Tags swapped from `SceneObject.*` to `UW.Taxonomy.*` namespace
