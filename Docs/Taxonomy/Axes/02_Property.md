# Axis 2: Property — What Does It HAVE?

> Behavioral properties describing what an object HAS or CAN DO passively.
> Properties are typically assigned via IMPLIES relations from Taxonomy tags.
>
> **Header:** `Public/Taxonomy/UWPropertyTags.h` (~115 tags)

---

## Physical
```
UW.Property.Physical
  Breakable | Holdable | Heavy | Light | Climbable | Movable | Fixed | Floating | Elastic | Fragile
  Durable | Buoyant | Magnetic | Sticky | Slippery | Rigid | Flexible | Compressible | Hollow | Solid
  Porous | Waterproof | Airtight
```

---

## Inventory
```
UW.Property.Inventory
  Pickable | Stackable | Consumable | Equippable | QuestItem | KeyItem | Craftable
  CraftMaterial | Droppable | Tradeable | Unique | Upgradeable | Rechargeable | Perishable
```

---

## Combat
```
UW.Property.Combat
  Throwable | Explosive | Shield | Ammo | Armor | Trap | Turret | Deployable | AreaDenial

UW.Property.Combat.Weapon
  Melee | Ranged
```

---

## Economy
```
UW.Property.Economy
  Sellable | Valuable | Cheap | Tradeable | Currency | Rare | Stolen | Contraband
```

---

## Social
```
UW.Property.Social
  Sittable | Sleepable | Readable | Playable | Decorative | Openable | Lockable
  Container | Drinkable | Musical | Writable | Examinable | Pettable
```

---

## Environment
```
UW.Property.Environment
  LightSource | HeatSource | ColdSource | WaterSource | Hazardous | Cover | Destructible
  Climbable | Flammable | Conductive | Radioactive | Shelter | Growable | Harvestable
```

---

## Visual
```
UW.Property.Visual
  Shiny | Glowing | Transparent | Animated | Large | Small | Camouflaged | Colorful | Dark | Pulsing | Emissive
```

---

## Material
```
UW.Property.Material
  Wood | Metal | Stone | Glass | Ceramic | Fabric | Organic | Plastic | Crystal | Liquid | Leather | Paper | Ice | Energy
```

---

## Audio
```
UW.Property.Audio
  Loud | Quiet | Ambient | Musical | Alarming | Rhythmic
```

---

## Relation to Other Axes

Properties are the **bridge** between Taxonomy (static identity) and runtime behavior:

| From Axis | Relation | To Property | Example |
|-----------|----------|-------------|---------|
| Taxonomy | IMPLIES | Property | `Furniture.Chair` → `Physical.Breakable` |
| Signal | REACTS with | Property | `Signal.Environment.FireStarted` + `Property.Environment.Flammable` → `State.Combat.Burning` |
| Property | enables | Affordance | `Property.Social.Sittable` → `Affordance.Traverse.SitOn` |

Properties answer: **given what this IS (Taxonomy), what behaviors does it exhibit?**
