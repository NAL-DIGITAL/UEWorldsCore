# Domain: ProcGen — Procedural Generation

> Generation methods, constraints, scope, phases, quality, seeds, and distribution.
>
> **Header:** `Public/Core/UWProcGenTags.h` (~61 tags)

---

## ProcGen.Method
```
UW.ProcGen.Method
  WFC | Perlin | Voronoi | BSP | Cellular | LSystem | MarchingCubes | Poisson | DiamondSquare | Midpoint | Erosion | AgentBased
```

## ProcGen.Constraint
```
UW.ProcGen.Constraint
  Symmetry | Connectivity | Density | Spacing | Gradient | Boundary | Exclusion | Adjacency | Alignment | MinDistance | MaxDistance
```

## ProcGen.Scope
```
UW.ProcGen.Scope
  World | Region | Chunk | Building | Room | Detail | Vegetation | Population | Path | Dungeon | Cave | River | Coastline
```

## ProcGen.Phase
```
UW.ProcGen.Phase
  Terrain | Structure | Vegetation | Population | Detail | Lighting | Navigation | Validation
```

## ProcGen.Quality
```
UW.ProcGen.Quality
  Draft | Preview | Production | Cinematic
```

## ProcGen.Seed
```
UW.ProcGen.Seed
  Random | Fixed | Incremental | Derived | PlayerBased
```

## ProcGen.Distribution
```
UW.ProcGen.Distribution
  Uniform | Clustered | Scattered | Linear | Radial | NoiseWeighted | BiomeWeighted | ElevationWeighted
```
