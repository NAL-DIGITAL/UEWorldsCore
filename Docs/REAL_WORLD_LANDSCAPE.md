# Real-World Baked Landscapes

How to build shippable, offline levels of real places with LandscapeCombinator, make them look
good at flight altitudes from 2 m to 2 km, and bring them alive with data-driven layers.
Companion to `UWTransport/docs/MODULAR_FLIGHT.md` (the vehicles that fly over them).

## 1. What can be shipped

| Source | Content | Licence for a commercial build |
|---|---|---|
| swisstopo (CH) | swissIMAGE 10 cm ortho, swissALTI3D 0.5 m DEM, swissSURFACE3D LiDAR, swissBUILDINGS3D LoD2 | Open, attribution |
| PLATEAU (JP) | Textured LoD2 CityGML, 200+ cities, LoD3 in central Tokyo; also 3D Tiles | CC BY 4.0 |
| 3D BAG + AHN (NL) | LoD1.2/1.3/2.2 buildings (CityJSON, OBJ, 3D Tiles), 10 pts/m² LiDAR | CC BY 4.0 / open |
| Berlin, Helsinki | City-wide textured reality meshes | Open (verify exact licence id) |
| UK EA LiDAR, USGS 3DEP + NAIP, IGN (FR) | 1 m DEM/LiDAR, 20–60 cm ortho | OGL / public domain / Licence Ouverte |
| Copernicus DEM 30 m, Sentinel-2 10 m | Global fallback | Free, attribution |
| OSM / Overture | Roads, buildings, land use, water, POI | ODbL: ship baked meshes, never the vector DB |
| Google 3D Tiles, Cesium ion, Mapbox, Esri hosted | — | **Online only.** No caching, no offline, no geometry extraction |

## 2. Pipeline (LandscapeCombinator, editor-time)

LandscapeCombinator ships inside UEWorldsCore (`LandscapeCombinator/`, v0.8). Verified modules:
ImageDownloader (IGN, USGS 3DEP, swissALTI3D, Viewfinder, WMS/XYZ, Mapbox/MapTiler preview, local
files), SplineImporter (Overpass short queries + GDAL vectors → splines carrying `UOSMUserData`
tags), BuildingsFromSplines (walls from a segment grammar, roofs Flat/Hip/Gable/Point, ISM
attachments for windows/doors, OSM `height`/`building:levels`), RoadsFromSplines, LandscapeTexturer
(ortho as decal/material), `PCGOGRFilter` (PCG points filtered by OSM geometry), HeightmapModifier
(blend adjacent landscapes).

1. **Terrain** — DEM → Landscape (World Partition proxies on). 1 m LiDAR where available, else
   Copernicus 30 m plus swissALTI/3DEP patches.
2. **Ground texture** — ortho tiles through `ml_pipeline/ortho_enhance` → macro albedo ×4,
   pseudo-height, normal, roughness, per-class layer weights. Material: per-layer detail sets
   (grass, asphalt, soil, roof, water) tiled at 0.5–2 m and tinted by the macro albedo, fading to
   pure ortho with distance. This is the MSFS approach: real colour everywhere, real detail up close.
3. **Roads** — OSM `highway` splines → RoadBuilder (lanes, markings, junctions, OpenDRIVE export)
   or RoadsFromSplines for minor ways. Sidewalks by offsetting centrelines (SUMO does the same).
4. **Buildings** — LoD2 CityGML where it exists (PLATEAU SDK / citygml-tools → glTFRuntime),
   otherwise BuildingsFromSplines from OSM/Overture footprints. Pick the facade kit from
   `building=*`, `building:levels`, `landuse` (residential / commercial / industrial / religious).
5. **Vegetation and furniture** — PCG with `PCGOGRFilter`: trees in `landuse=forest`/`natural=wood`
   with heights from LiDAR DSM−DTM, street lamps and benches from `amenity`, fences from `barrier`,
   parked cars on `amenity=parking`.
6. **Water** — `natural=water` polygons and `waterway` splines → Water plugin bodies.

## 3. Living layers (order by cost)

| Layer | Data | Reuse | Effort |
|---|---|---|---|
| Sun + weather | SunPosition plugin (lat/lon/date), Open-Meteo / METAR → `UWWeatherSubsystem` | extend `UWDayNightCycle` | 1.5–3 pw |
| Birds | water/park masks (`material_id.png` from ortho_enhance or OSM raster) | `UWCrowdSubsystem` boids, `Falcon` preset for the player | 1–2 pw |
| Live aircraft | OpenSky (prototype), FR24 API (commercial) | `UWFlightComponent` autopilot to smooth 5–10 s updates | 2–3 pw |
| Ships | AIS (Kystverket, Digitraffic, NOAA open; aisstream unclear) | kinematic boats on water mask | 1.5–2.5 pw |
| Crowds | GHS-POP / WorldPop density, offset sidewalks | MassCrowd + ZoneGraph, or boids on mask MVP | 4–8 pw |
| Traffic | OSM/Overture segments + connectors | ZoneGraph + MassTraffic extraction (Myxcil/MassTraffic-Test), kinematic spline followers first | 8–14 pw |

Windows glow at night from a luminance/height mask and the NASA Black Marble raster; street lamps
from OSM `highway=street_lamp` become real lights; shop signs from `shop`/`name`.

## 4. Texture quality: what is realistic

* Best open ortho is 10 cm/px (Switzerland). Typical is 20–60 cm/px. At 2 m altitude a bird sees
  each ground pixel as 5–30 cm: never enough on its own.
* Upscaling (Real-ESRGAN) gives clean ×4 for mid distance (50–300 m) and hallucinates texture
  below that. Use it for the macro map, not as the final detail.
* Depth/normal from a single photo (DeepBump, or the band-pass heuristic in ortho_enhance) gives
  believable micro-relief for shading, not geometry. Buildings and trees must be real meshes.
* The reliable close-range source of detail is the per-class detail material driven by the land
  cover mask. That is what ortho_enhance produces and what LandscapeCombinator lacks out of the box.
* Baked shadows in imagery: prefer flights with diffuse light (metadata in swisstopo/IGN), or run a
  de-shadowing pass; the dynamic sun will otherwise double-shadow the ground.

## 5. Two world modes

* **Curated offline** — the pipeline above, full collision, lighting, multiplayer (Replication
  Graph works; Cesium dedicated servers do not).
* **Online free flight** — Cesium for Unreal + Google 3D Tiles for "fly anywhere", single-player or
  listen-server, low-altitude quality caveats, ~0.006 $ per session on the project key.

Both modes read the same OSM-derived masks for gameplay (landing zones, no-fly over `aeroway`,
bird spawns over water and parks), so missions generated by QuestGen work in either.
