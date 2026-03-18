# Axis 1: Taxonomy — What IS It?

> Object classification. Every mesh/actor in the world gets a taxonomy tag describing what it IS.
>
> **Header:** `Public/Taxonomy/UWTaxonomyTags.h` (~332 tags)

---

## Category.Natural

### Vegetation
```
UW.Taxonomy.Category.Natural.Vegetation
  Tree | Bush | Flower | Grass | Vine | Mushroom | Moss | Crop | Seaweed | DeadTree
```

### Rock
```
UW.Taxonomy.Category.Natural.Rock
  Boulder | Cliff | Pebble | Stalagmite | Crystal | Ore
```

### Water
```
UW.Taxonomy.Category.Natural.Water
  Pond | River | Lake | Waterfall | Spring | Well | Ocean
```

### Terrain
```
UW.Taxonomy.Category.Natural.Terrain
  Ground | Hill | Cave | Cliff | Sand | Snow | Mud | Lava
```

---

## Category.Structure
```
UW.Taxonomy.Category.Structure
  Wall | Floor | Ceiling | Pillar | Stairs | Door | Window | Fence | Bridge | Arch
  Roof | Gate | Tower | Ramp | Ladder | Balcony | Chimney | Drain | Elevator | Platform
```

---

## Category.Furniture
```
UW.Taxonomy.Category.Furniture
  Chair | Table | Bed | Shelf | Cabinet | Chest | Bench | Desk | Throne
  Wardrobe | Mirror | Rug | Curtain | Counter | Stool | Hammock | Altar
```

---

## Category.Prop
```
UW.Taxonomy.Category.Prop
  Container | Barrel | Crate | Pot | Weapon | Tool | Food | Book | Candle | Lantern
  Sign | Flag | Banner | Statue | Painting | Trophy | Clock | Globe | Map | Rope
  Chain | Bag | Sack | Urn | Coin | Key | Scroll | Potion | Gem | Skull | Instrument | Toy
```

---

## Category.Mechanical
```
UW.Taxonomy.Category.Mechanical
  Lever | Button | Wheel | Gear | Pipe | Valve | Piston | Pulley
  Conveyor | Trap | Turret | Dispenser | Terminal | Switch | PressurePlate
```

---

## Category.Lighting
```
UW.Taxonomy.Category.Lighting
  Lamp | Torch | Chandelier | Fireplace | Campfire | Brazier | Sconce | Streetlight | Spotlight | Neon | Candelabra
```

---

## Category.Vehicle
```
UW.Taxonomy.Category.Vehicle
  Cart | Boat | Wagon | Ship | Raft | Car | Truck | Motorcycle | Tank
  Helicopter | Aircraft | Spaceship | Mech | Horse | Bicycle | Train
```

---

## Category.Creature

### Base
```
UW.Taxonomy.Category.Creature
  Humanoid | Robot | Alien
```

### Animal
```
UW.Taxonomy.Category.Creature.Animal
  Domestic | Wild | Bird | Fish | Insect
```

### Monster
```
UW.Taxonomy.Category.Creature.Monster
  Undead | Beast | Demon | Dragon | Elemental | Golem | Spirit
```

---

## Category.Weapon
```
UW.Taxonomy.Category.Weapon
  Sword | Axe | Mace | Hammer | Spear | Dagger | Staff | Bow | Crossbow | Wand | Shield
  Pistol | Rifle | Shotgun | SMG | Sniper | RocketLauncher | Grenade | Mine | Turret | Flamethrower | Whip
```

---

## Category.Clothing
```
UW.Taxonomy.Category.Clothing
  Helmet | Hat | Mask | Chestplate | Robe | Shirt | Gloves | Gauntlets | Pants
  Leggings | Boots | Sandals | Cape | Belt | Ring | Amulet | Crown | Backpack
```

---

## Category.Consumable

### Food
```
UW.Taxonomy.Category.Consumable.Food
  Fruit | Meat | Bread | Cooked | Raw
```

### Drink
```
UW.Taxonomy.Category.Consumable.Drink
  Water | Ale | Potion
```

### Other
```
UW.Taxonomy.Category.Consumable
  Medicine | Poison | Scroll | Grenade | Ammo
```

---

## Category.Resource

### Base
```
UW.Taxonomy.Category.Resource
  Wood | Stone | Fabric | Leather | Crystal | Herb | Bone | Fuel | Electronics
```

### Metal
```
UW.Taxonomy.Category.Resource.Metal
  Iron | Gold | Silver | Copper
```

---

## Category.Effect
```
UW.Taxonomy.Category.Effect
  Particle | Decal | Fog | Smoke | Fire | Water | Magic | Explosion | Weather | Audio
```

---

## Material (cross-cutting)
```
UW.Taxonomy.Material
  Wood | Stone | Metal | Glass | Fabric | Crystal | Bone | Ice | Leather | Ceramic
  Plastic | Rubber | Concrete | Paper | Organic | Liquid | Energy | Composite | Sand | Clay | Wax | Obsidian | Marble
```

---

## Function (behavioral classification)
```
UW.Taxonomy.Function
  Destructible | Interactable | Container | Climbable | Sittable | LightSource | Physics | Hazard
  Pickup | Blocking | Decoration | Switch | Door | Platform | Spawner | Teleporter | Trigger
  Waypoint | CoverPoint | Mountable | Readable | Stackable | Craftable | Lockable | Pushable | Throwable
```

---

## Size
```
UW.Taxonomy.Size
  Tiny | Small | Medium | Large | Huge | Colossal
```

---

## Style (visual/era classification)
```
UW.Taxonomy.Style
  Medieval | Fantasy | Modern | SciFi | Steampunk | PostApocalyptic | Horror | Gothic | Industrial
  Asian | Egyptian | Roman | Viking | Tribal | Cyberpunk | Western | Underwater | Alien | Cartoon | Realistic
```

---

## Condition (object state at spawn)
```
UW.Taxonomy.Condition
  Pristine | Good | Worn | Damaged | Ruined | Rusted | Overgrown | Frozen | Burning | Waterlogged
```

---

## Rarity
```
UW.Taxonomy.Rarity
  Common | Uncommon | Rare | Epic | Legendary | Mythic | Unique
```

---

## Usage

Taxonomy tags are the **primary** axis — they determine what an object IS. The auto-wrapper system (`UWTaxonomySubsystem::ClassifyAndWrap`) reads a mesh's taxonomy tag and automatically adds appropriate Property/Affordance tags via IMPLIES relations.

Example: A mesh tagged `Taxonomy.Category.Furniture.Chair` automatically gets:
- `Property.Physical.Breakable` (via IMPLIES)
- `Property.Social.Sittable` (via IMPLIES)
- `Affordance.Traverse.SitOn` (via IMPLIES)
- `Affordance.Satisfy.Rest` (via IMPLIES, weight=0.3)
