# Relation: IMPLIES — Static Taxonomy → Property/Affordance

> When an object is classified with a Taxonomy tag, it automatically receives
> the implied Property and Affordance tags. Applied at classification time (auto-wrapper).
>
> **Type:** Static, deterministic
> **Direction:** Taxonomy → Property, Taxonomy → Affordance
> **Storage:** DataTable of `FUWTagRelation` with `RelationType = IMPLIES`

---

## Furniture

| Taxonomy Tag | → Implied Tags | Weight |
|-------------|----------------|--------|
| `Furniture.Chair` | `Property.Physical.Breakable` | 1.0 |
| `Furniture.Chair` | `Property.Social.Sittable` | 1.0 |
| `Furniture.Chair` | `Affordance.Traverse.SitOn` | 1.0 |
| `Furniture.Chair` | `Affordance.Satisfy.Rest` | 0.3 |
| `Furniture.Chair` | `Affordance.Grasp.Push` | 0.8 |
| `Furniture.Bed` | `Property.Social.Sleepable` | 1.0 |
| `Furniture.Bed` | `Affordance.Traverse.LieOn` | 1.0 |
| `Furniture.Bed` | `Affordance.Satisfy.Rest` | 1.0 |
| `Furniture.Table` | `Property.Physical.Breakable` | 1.0 |
| `Furniture.Table` | `Affordance.Grasp.Stack` | 0.5 |
| `Furniture.Chest` | `Property.Social.Container` | 1.0 |
| `Furniture.Chest` | `Property.Social.Lockable` | 0.7 |
| `Furniture.Chest` | `Affordance.Contain.PutInto` | 1.0 |
| `Furniture.Chest` | `Affordance.Contain.TakeFrom` | 1.0 |
| `Furniture.Shelf` | `Property.Social.Container` | 0.8 |
| `Furniture.Shelf` | `Affordance.Contain.Store` | 1.0 |
| `Furniture.Throne` | `Property.Social.Sittable` | 1.0 |
| `Furniture.Throne` | `Affordance.Traverse.SitOn` | 1.0 |
| `Furniture.Throne` | `Affordance.Satisfy.Rest` | 0.5 |
| `Furniture.Hammock` | `Property.Social.Sleepable` | 0.8 |
| `Furniture.Hammock` | `Affordance.Traverse.LieOn` | 1.0 |
| `Furniture.Hammock` | `Affordance.Satisfy.Rest` | 0.8 |

## Lighting

| Taxonomy Tag | → Implied Tags | Weight |
|-------------|----------------|--------|
| `Lighting.Torch` | `Property.Environment.LightSource` | 1.0 |
| `Lighting.Torch` | `Property.Environment.HeatSource` | 0.5 |
| `Lighting.Torch` | `Affordance.Provide.Light` | 1.0 |
| `Lighting.Torch` | `Affordance.Provide.Heat` | 0.3 |
| `Lighting.Torch` | `Affordance.Activate.Ignite` | 1.0 |
| `Lighting.Campfire` | `Property.Environment.LightSource` | 1.0 |
| `Lighting.Campfire` | `Property.Environment.HeatSource` | 1.0 |
| `Lighting.Campfire` | `Affordance.Provide.Light` | 1.0 |
| `Lighting.Campfire` | `Affordance.Provide.Heat` | 1.0 |
| `Lighting.Campfire` | `Affordance.Satisfy.Warmth` | 0.8 |
| `Lighting.Campfire` | `Affordance.Transform.Cook` | 0.6 |
| `Lighting.Fireplace` | `Property.Environment.LightSource` | 1.0 |
| `Lighting.Fireplace` | `Property.Environment.HeatSource` | 1.0 |
| `Lighting.Fireplace` | `Affordance.Satisfy.Warmth` | 1.0 |
| `Lighting.Chandelier` | `Property.Environment.LightSource` | 1.0 |
| `Lighting.Chandelier` | `Affordance.Provide.Light` | 1.0 |

## Natural

| Taxonomy Tag | → Implied Tags | Weight |
|-------------|----------------|--------|
| `Natural.Vegetation.Tree` | `Property.Physical.Climbable` | 0.6 |
| `Natural.Vegetation.Tree` | `Property.Environment.Harvestable` | 0.8 |
| `Natural.Vegetation.Tree` | `Affordance.Traverse.ClimbOn` | 0.6 |
| `Natural.Vegetation.Tree` | `Affordance.Provide.Shade` | 0.7 |
| `Natural.Vegetation.Tree` | `Affordance.Provide.Cover` | 0.5 |
| `Natural.Vegetation.Mushroom` | `Property.Inventory.Pickable` | 1.0 |
| `Natural.Vegetation.Mushroom` | `Affordance.Consume.Eat` | 0.8 |
| `Natural.Vegetation.Crop` | `Property.Environment.Harvestable` | 1.0 |
| `Natural.Vegetation.Crop` | `Property.Environment.Growable` | 1.0 |
| `Natural.Water.Pond` | `Affordance.Traverse.SwimIn` | 1.0 |
| `Natural.Water.Pond` | `Affordance.Satisfy.Thirst` | 0.5 |
| `Natural.Water.River` | `Affordance.Traverse.SwimIn` | 0.8 |
| `Natural.Water.Waterfall` | `Affordance.Provide.Sound` | 1.0 |
| `Natural.Water.Well` | `Affordance.Satisfy.Thirst` | 1.0 |
| `Natural.Rock.Boulder` | `Property.Physical.Heavy` | 1.0 |
| `Natural.Rock.Boulder` | `Affordance.Provide.Cover` | 0.7 |

## Structure

| Taxonomy Tag | → Implied Tags | Weight |
|-------------|----------------|--------|
| `Structure.Door` | `Property.Social.Openable` | 1.0 |
| `Structure.Door` | `Property.Social.Lockable` | 0.7 |
| `Structure.Door` | `Affordance.Traverse.PassThrough` | 1.0 |
| `Structure.Door` | `Affordance.Activate.Toggle` | 1.0 |
| `Structure.Stairs` | `Affordance.Traverse.WalkOn` | 1.0 |
| `Structure.Ladder` | `Property.Physical.Climbable` | 1.0 |
| `Structure.Ladder` | `Affordance.Traverse.ClimbOn` | 1.0 |
| `Structure.Wall` | `Property.Physical.Fixed` | 1.0 |
| `Structure.Wall` | `Affordance.Provide.Cover` | 0.8 |
| `Structure.Wall` | `Affordance.Provide.Shelter` | 0.5 |
| `Structure.Window` | `Property.Visual.Transparent` | 0.8 |
| `Structure.Bridge` | `Affordance.Traverse.WalkOn` | 1.0 |
| `Structure.Fence` | `Affordance.Traverse.JumpOver` | 0.6 |

## Mechanical

| Taxonomy Tag | → Implied Tags | Weight |
|-------------|----------------|--------|
| `Mechanical.Lever` | `Affordance.Activate.Pull` | 1.0 |
| `Mechanical.Button` | `Affordance.Activate.Press` | 1.0 |
| `Mechanical.Wheel` | `Affordance.Activate.Turn` | 1.0 |
| `Mechanical.Valve` | `Affordance.Activate.Turn` | 1.0 |
| `Mechanical.Switch` | `Affordance.Activate.Toggle` | 1.0 |
| `Mechanical.PressurePlate` | `Affordance.Activate.Press` | 1.0 |
| `Mechanical.Trap` | `Property.Combat.Trap` | 1.0 |
| `Mechanical.Turret` | `Property.Combat.Turret` | 1.0 |
| `Mechanical.Dispenser` | `Property.Social.Container` | 0.8 |

## Consumable

| Taxonomy Tag | → Implied Tags | Weight |
|-------------|----------------|--------|
| `Consumable.Food.*` | `Property.Inventory.Consumable` | 1.0 |
| `Consumable.Food.*` | `Affordance.Consume.Eat` | 1.0 |
| `Consumable.Food.*` | `Affordance.Satisfy.Hunger` | 0.5–1.0 |
| `Consumable.Drink.*` | `Property.Inventory.Consumable` | 1.0 |
| `Consumable.Drink.*` | `Affordance.Consume.Drink` | 1.0 |
| `Consumable.Drink.*` | `Affordance.Satisfy.Thirst` | 0.5–1.0 |
| `Consumable.Medicine` | `Property.Inventory.Consumable` | 1.0 |
| `Consumable.Medicine` | `Affordance.Provide.Healing` | 1.0 |
| `Consumable.Poison` | `Property.Inventory.Consumable` | 1.0 |

## Weapon

| Taxonomy Tag | → Implied Tags | Weight |
|-------------|----------------|--------|
| `Weapon.Sword` | `Property.Combat.Weapon.Melee` | 1.0 |
| `Weapon.Sword` | `Property.Inventory.Equippable` | 1.0 |
| `Weapon.Sword` | `Affordance.Grasp.Wield` | 1.0 |
| `Weapon.Sword` | `Affordance.Transform.Cut` | 0.8 |
| `Weapon.Bow` | `Property.Combat.Weapon.Ranged` | 1.0 |
| `Weapon.Bow` | `Property.Inventory.Equippable` | 1.0 |
| `Weapon.Bow` | `Affordance.Activate.Aim` | 1.0 |
| `Weapon.Bow` | `Affordance.Activate.Fire` | 1.0 |
| `Weapon.Rifle` | `Property.Combat.Weapon.Ranged` | 1.0 |
| `Weapon.Rifle` | `Property.Combat.Ammo` | 1.0 |
| `Weapon.Rifle` | `Affordance.Activate.Aim` | 1.0 |
| `Weapon.Rifle` | `Affordance.Activate.Fire` | 1.0 |
| `Weapon.Rifle` | `Affordance.Activate.Reload` | 1.0 |
| `Weapon.Shield` | `Property.Combat.Shield` | 1.0 |
| `Weapon.Grenade` | `Property.Combat.Explosive` | 1.0 |
| `Weapon.Grenade` | `Property.Combat.Throwable` | 1.0 |
| `Weapon.Grenade` | `Affordance.Grasp.Throw` | 1.0 |

## Prop

| Taxonomy Tag | → Implied Tags | Weight |
|-------------|----------------|--------|
| `Prop.Container` | `Property.Social.Container` | 1.0 |
| `Prop.Container` | `Affordance.Contain.PutInto` | 1.0 |
| `Prop.Barrel` | `Property.Physical.Breakable` | 0.8 |
| `Prop.Barrel` | `Property.Social.Container` | 0.7 |
| `Prop.Crate` | `Property.Physical.Breakable` | 0.8 |
| `Prop.Crate` | `Property.Social.Container` | 0.7 |
| `Prop.Book` | `Property.Social.Readable` | 1.0 |
| `Prop.Book` | `Affordance.Consume.Read` | 1.0 |
| `Prop.Book` | `Affordance.Provide.Information` | 0.8 |
| `Prop.Book` | `Affordance.Satisfy.Knowledge` | 0.5 |
| `Prop.Key` | `Property.Inventory.KeyItem` | 1.0 |
| `Prop.Key` | `Affordance.Activate.Unlock` | 1.0 |
| `Prop.Scroll` | `Property.Social.Readable` | 1.0 |
| `Prop.Scroll` | `Affordance.Consume.Read` | 1.0 |
| `Prop.Potion` | `Property.Inventory.Consumable` | 1.0 |
| `Prop.Potion` | `Affordance.Consume.Drink` | 1.0 |
| `Prop.Instrument` | `Property.Social.Musical` | 1.0 |
| `Prop.Instrument` | `Affordance.Satisfy.Entertainment` | 0.7 |

---

## Notes

- Weights: `1.0` = always true, `0.0–0.9` = probability/relevance
- Wildcard `*` patterns match all children (e.g., `Consumable.Food.*` applies to Fruit, Meat, etc.)
- GameFeaturePlugins can add their own IMPLIES rules via additional DataTable rows
- The auto-wrapper reads these rules at `UWTaxonomySubsystem::ClassifyAndWrap()`
