# Auto-Tagging Cascade — Phase 2 Reference

Phase 2 extends the Phase 1 cascade orchestrator with three new stages and a
worlds-service share-cache tier.

## Stages

| Stage | Class | Axes populated | Trigger |
|-------|-------|----------------|---------|
| Stage 2 RichVision | `UUWStage2RichVision` | Function, Material | Function axis empty |
| Stage 3 PartLevel  | `UUWStage3PartLevel`  | Affordance         | Affordance empty |
| Stage 4 SceneGraph | `UUWSceneAnalyzer`    | Spatial, Navigation, Lighting, Environment.Reverb | Level save / `uw.AutoTag.Scene` |

Stage 4 is a `UWorldSubsystem`, not an `IUWStageRunner` — it runs on the whole
level, not per-asset.

## New backend endpoints (wan2gp)

- `POST /v1/label/rich-vision` — Molmo2 + PBR overlay
- `POST /v1/label/part-seg` — SAM2 mask centroids → named affordance sockets
- `POST /v1/label/scene-graph` — overview render → `room_caption` + spatial tags

All share the Phase 1 request/response envelope:
- Request: `image_b64`, `views`, `asset_hash`, `allowed_tags`, `min_confidence`, `max_tags_per_axis`, `timeout_ms`
- Response: `axes: {AxisName: {tags, confidence, source}}`, `provenance: {model, latency_ms}`

`provenance` is **nested** — the UE-side `FUWBackendContract::ParseResponse`
reads `provenance.model` and `provenance.latency_ms`, NOT top-level fields.

## Heuristic affordance probes (UE-side, no ML)

| Probe | Class | Generates | Heuristic |
|-------|-------|-----------|-----------|
| Sittable | `FUWSittableProbe` | `Seat_N` | 35–55 cm height, ≥35×35 cm horizontal face, up-facing normal |
| Climbable | `FUWClimbableProbe` | `ClimbStart_N` | ≥150 cm vertical face + landing area above |
| Container | `FUWContainerProbe` | `Storage_N` | Cavity > 8000 cm³ + opening (top or drawer) |
| Door | `FUWDoorWindowProbe` | `Door_N` | Thin (≤15 cm) + tall (≥150 cm) + wide (≥60 cm) + wall-adjacent |
| Window | `FUWDoorWindowProbe` | `Window_N` | Wall hole ≥60×40 cm |

Sockets attach to actor via `UUWAffordanceSocketsComponent`.

Canonical affordance tags (verified in `UWInteractionTags.cpp`):
- `UW.Affordance.Sittable` (NOT `Sit`)
- `UW.Affordance.Climbable` (NOT `Climb`)
- `UW.Affordance.Hideable` (used for Container — NOT `Store`)
- `UW.Affordance.Openable` (used for Door + Window — NOT `Open`)
- `UW.Affordance.Grabbable` (NOT `Grasp`)

## Scene analysis primitives

| Class | Purpose |
|-------|---------|
| `FUWSpatialClusterer` | Classic DBSCAN on 3D points → cluster labels |
| `FUWNavMeshTopology` | Iterative Tarjan articulation-point + dead-end + loop detection. Refined "choke" = articulation that produces ≥2-node partitions on both sides (excludes degree-2 chains). |
| `FUWCoverVantageProbes` | Boolean tests for cover candidates (height + width + LOS) and vantage candidates (height-above-median + LOS coverage) |
| `FUWLightingAggregator` | Bright/dark zone classification + switchable count |
| `FUWReverbZoneFitter` | Volume → Small/Medium/Large (m³ thresholds: 80, 1500) |

## Settings (`UUWAutoLabelSettings`)

- `bEnableStage2`, `bEnableStage3` — per-stage feature flags
- `bEnableShareCache`, `ShareCacheUrl` — opt-in worlds-service tier
- `bPreferLocalCLIP` — Stage 1 path selector (optional local vision provider registered via `IModularFeatures` under `IUWLocalVisionClassifierFeature::GetModularFeatureName()`, implemented by the separate `UWVisionTagger` plugin with zero compile dependency from `UWAutoLabel`, vs remote `/v1/label/whole-mesh`)

## Console commands

- `uw.AutoTag.Asset <path>` — single asset (Phase 1)
- `uw.AutoTag.Level` — every static mesh in level (Phase 1)
- `uw.AutoTag.Scene` — DBSCAN clustering of actor positions (Phase 2)

## Share-cache tier

`UUWTagProfileStore::TryShareCacheLookup(content_hash, out)` consults the
worlds-service at `bEnableShareCache=true`. The cascade orchestrator
short-circuits the stage loop on a hit and returns
`FUWCascadeRunResult{bUsedShareCache=true}`.

worlds-service endpoints:
- `GET /api/v1/tag-cache/{content_hash}` — fetch (404 if missing or `allow_share=false`)
- `PUT /api/v1/tag-cache/{content_hash}` — store/overwrite

## Test inventory (UE automation)

Phase 2 adds the following test families (each runnable via
`Automation RunTests <prefix>`):

| Prefix | Count | Coverage |
|--------|------:|----------|
| `UEWorlds.AutoLabel.Tags.Phase2*` | 1 | All 13 new tags registered |
| `UEWorlds.AutoLabel.Capture.*` | 5 | JPEG encoder, capture cache, real-capture Stage 1 |
| `UEWorlds.AutoLabel.PBR.*` | 8 | Sampler synthetic/empty/variance, classifier metal/wood/glass/emissive |
| `UEWorlds.AutoLabel.Stage2.*` | 5 | Skeleton, BackendMerge, PBRMaterialMerge, EmissiveAddsLightSource, SkippedDefault |
| `UEWorlds.AutoLabel.Affordance.Sockets*` | 3 | AddGet, OverwriteByName, Remove |
| `UEWorlds.AutoLabel.Probes.*` | ~15 | Sittable (4), Climbable (3), Container (4), Door/Window (3) |
| `UEWorlds.AutoLabel.Stage3.*` | 4 | Skeleton, MergeSockets, SAM2Merge, NoMeshNoChange |
| `UEWorlds.AutoLabel.Scene.*` | ~14 | Analyzer (3), DBSCAN (3), NavTopology (3), Cover/Vantage (5), Lighting (2), Reverb (3) |
| `UEWorlds.AutoLabel.ShareCache.*` | 2 | MockRoundTrip, DisabledNoMockCall |
| `UEWorlds.AutoLabel.Cascade.*` | 4 | Integration, Stage2/3Registered, ShareCacheShortCircuit |
| `UEWorlds.AutoLabel.Stage1.LocalAdapter*` | 2 | MapsLabel, Unknown |
| `UEWorlds.AutoLabel.Console.Scene*` | 1 | SceneRegistered |
| `UEWorlds.AutoLabel.Phase2.CascadeChair` | 1 | End-to-end cascade with mock backend |
| `UEWorlds.AutoLabel.Golden.*` | 7 | 5 Phase 1 (Chair/Lamp/Barrel/Crate/Rock) + 2 Phase 2 (Bookshelf/Streetlamp) |

## wan2gp backend test inventory (pytest)

- `tests/test_label_rich_vision.py` — 3 tests
- `tests/test_label_part_seg.py` — 3 tests
- `tests/test_label_scene_graph.py` — 2 tests

## worlds-service test inventory (pytest)

- `src/test/test_tag_share_cache.py` — 7 tests (insert, update, hash mismatch,
  Pydantic validation, roundtrip, missing → 404, private → 404)

## Real-model inference status (2026-06-04 update)

**All four backend pipelines now use REAL models** via `VisionModelManager`:

| Pipeline | Real model | Loaded via | Status |
|----------|-----------|------------|--------|
| `whole-mesh` | Florence-2-base | `D:/ML_Models/nalworlds-gen/vision/florence2` (local) | live |
| `rich-vision` | Molmo2-4B | HF `allenai/Molmo2-4B` (float16, ~9GB; 8bit fallback) | live |
| `part-seg` | Florence-2 OPEN_VOCABULARY_DETECTION | local | live (Florence detection; SAM2 deferred — needs user prompts) |
| `scene-graph` | Florence-2 DETAILED_CAPTION + leaf-substring match | local | live |

The earlier "stub" versions (returning the first allowed tag per axis) have been
removed in wan2gp commit `f1375a9`. Endpoints are async and inject the manager
via `request.app.state.vision_manager` (mirrors `app/api/vision.py`).
Tests mock the manager via `AsyncMock` — see `tests/test_label_*.py`.

## Known gaps / Phase 3 candidates

- Stage 4 SceneGraph sub-analyses (DBSCAN, NavMesh topology, Cover/Vantage,
  Lighting, Reverb) are individually unit-tested but not yet wired into the
  full `AnalyzeWorld` orchestration — `AnalyzeActorPositions` is wired,
  others stand alone for now.
- Local CLIP adapter only covers 8 label → tag entries
  (chair/table/lamp/crate/barrel/rock/bookshelf/streetlamp); broader
  vocabulary requires Stage 1 backend.
- Real-world heuristic probes use bounding-box approximations; full
  triangle-walking awaits Phase 3.
- worlds-service share-cache `PushShareCache` is a no-op in mock build; real
  PUT serialization is a Phase 3 task.
- Golden scene fixture (`Scene_DiningRoom.yaml`) is committed as a spec but
  the test driver only handles asset-level fixtures so far.
