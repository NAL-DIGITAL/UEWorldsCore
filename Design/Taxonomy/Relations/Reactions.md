# Relation: REACTS — Dynamic Signal + Property → State/Effect

> When a Signal fires AND an object has the matching Property, the object's State changes
> or an Effect is applied. This is the core of emergent gameplay.
>
> **Type:** Dynamic, event-driven (runtime)
> **Direction:** Signal + Property → State change / Effect application
> **Storage:** DataTable of `FUWTagRelation` with `RelationType = REACTS`

---

## Fire Reactions

| Signal | + Property | → Result | Weight |
|--------|-----------|----------|--------|
| `Signal.Environment.FireStarted` | `Property.Environment.Flammable` | `State.Combat.Burning` | 1.0 |
| `Signal.Environment.FireStarted` | `Property.Material.Wood` | `State.Combat.Burning` | 0.8 |
| `Signal.Environment.FireStarted` | `Property.Material.Metal` | — (no reaction) | 0.0 |
| `Signal.Environment.FireStarted` | `Property.Material.Paper` | `State.Combat.Burning` | 1.0 |
| `Signal.Environment.FireExtinguished` | `State.Combat.Burning` | Remove `Burning` | 1.0 |

## Water Reactions

| Signal | + Property | → Result | Weight |
|--------|-----------|----------|--------|
| `Signal.Environment.FloodStarted` | `Property.Material.Paper` | `Taxonomy.Condition.Waterlogged` | 1.0 |
| `Signal.Environment.FloodStarted` | `Property.Material.Metal` | → start `Reaction.Corrosion.Rustable` timer | 0.5 |
| `Signal.Environment.FloodStarted` | `Property.Material.Wood` | `Taxonomy.Condition.Waterlogged` | 0.7 |
| `Signal.Environment.FloodStarted` | `Property.Material.Fabric` | `Taxonomy.Condition.Waterlogged` | 1.0 |
| Water + Fire | — | `Signal.Environment.FireExtinguished` | 1.0 |

## Combat Reactions

| Signal | + Property/State | → Result | Weight |
|--------|-----------------|----------|--------|
| `Signal.Combat.Damage` | `Property.Physical.Breakable` | Check HP → `State.Primitive.Broken` | 1.0 |
| `Signal.Combat.Damage` | `Property.Physical.Fragile` | `State.Primitive.Broken` (lower threshold) | 1.0 |
| `Signal.Combat.Damage` | `Property.Physical.Durable` | Reduced damage | 0.5 |
| `Signal.Combat.Kill` | `State.Character.Alive` | `State.Character.Dying` | 1.0 |
| `Signal.Combat.Heal` | `State.Character.Dying` | `State.Character.Alive` | 1.0 |
| `Signal.Combat.ShieldBroken` | `State.Combat.Shielded` | Remove `Shielded` | 1.0 |

## Environment Reactions

| Signal | + Context | → Result | Weight |
|--------|----------|----------|--------|
| `Signal.Environment.WeatherChanged[Blizzard]` | Actor in `Zone.Exterior` | `State.World.Blizzard` effect | 1.0 |
| `Signal.Environment.WeatherChanged[Blizzard]` | `Property.Environment.Shelter` | No effect (protected) | 0.0 |
| `Signal.Environment.TimeOfDayChanged[Night]` | `Property.Environment.LightSource` | Auto-activate | 0.5 |
| `Signal.Environment.StructureCollapsed` | Actors in zone | `Signal.Combat.Damage` (area) | 1.0 |

## Interaction Reactions

| Signal | + Property | → Result | Weight |
|--------|-----------|----------|--------|
| `Signal.Interaction.Activated` | `Taxonomy.Category.Mechanical.Switch` | `State.Primitive.Active` | 1.0 |
| `Signal.Interaction.Activated` | `Taxonomy.Category.Mechanical.Switch` | Forward `Signal.Environment.SwitchToggled` | 1.0 |
| `Signal.Interaction.Unlocked` | `Property.Social.Lockable` | `State.Primitive.Unlocked` | 1.0 |
| `Signal.Interaction.Examined` | `Property.Social.Readable` | Display content UI | 1.0 |

## Electrical Reactions

| Signal | + Property | → Result | Weight |
|--------|-----------|----------|--------|
| `Signal.Environment.LightToggled` | `Physics.Electrical.Conductor` | Propagate signal | 1.0 |
| `Signal.Environment.LightToggled` | `Physics.Electrical.Insulator` | Block signal | 0.0 |
| Overload | `Physics.Electrical.Conductor` | `Signal.Environment.FireStarted` | 0.3 |

## Survival Reactions

| Signal | + Need/State | → Result | Weight |
|--------|-------------|----------|--------|
| `Signal.Survival.HungerCritical` | `Need.Physiological.Hunger > 0.9` | `State.Combat.Exhausted` | 1.0 |
| `Signal.Survival.Hypothermia` | `Need.Physiological.Warmth > 0.9` | `State.Character.Dying` (slow) | 0.5 |
| `Signal.Survival.DiseaseContracted` | `State.Character.Alive` | Add debuff, reduce stats | 1.0 |

---

## Reaction Chains

Reactions can cascade, creating emergent gameplay:

```
1. Player throws torch at wooden shelf
   Signal.Combat.Damage → Shelf (Property.Material.Wood)

2. Torch contact + Flammable wood
   Signal.Environment.FireStarted → Shelf.State = Burning

3. Fire spreads to adjacent objects
   For each neighbor with Property.Environment.Flammable:
     Signal.Environment.FireStarted → neighbor

4. Fire reaches barrel (Property.Combat.Explosive)
   Signal.Environment.FireStarted + Property.Combat.Explosive
   → Signal.Environment.ExplosionOccurred

5. Explosion damages all actors in radius
   Signal.Combat.Damage (area) → each actor

6. Structure takes critical damage
   Signal.Environment.StructureCollapsed → all actors in zone
```

This is all driven by tag relations — no hardcoded logic needed.
