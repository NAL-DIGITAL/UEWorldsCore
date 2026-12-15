# UEWorlds Complete Tag Taxonomy

> **Purpose:** Exhaustive reference of all GameplayTags available in the UEWorlds platform. Tags use the `UW.` prefix. Organized by the C++ header file where each group is declared. This document is the canonical source of truth for developers, AI agents, and content creators.
>
> **Convention:** All tags declared as `extern UEWORLDSCORE_API FNativeGameplayTag` in namespace `UWTags`. String format: `"UW.<Hierarchy>"`.
>
> **Status:** Reference document — tag names only. C++ implementation follows separately.

---

## File Map

| # | Header File | Domain | Tag Count |
|---|-------------|--------|-----------|
| 1 | `UWGameplayTags.h` | Core gameplay states, scoring, equipment, damage, teams | ~237 |
| 2 | `UWTaxonomyTags.h` | Object classification (what it IS) | ~332 |
| 3 | `UWPropertyTags.h` | Object behavioral properties (what it DOES) | ~115 |
| 4 | `UWSignalTags.h` | Signal Bus event taxonomy | ~185 |
| 5 | `UWAITags.h` | AI NPC cognition, brains, emotions, perception | ~167 |
| 6 | `UWAbilityTags.h` | GAS abilities, effects, status, attributes | ~113 |
| 7 | `UWEnvironmentTags.h` | World state: weather, time, biome, season | ~73 |
| 8 | `UWInteractionTags.h` | Player-world interaction types | ~56 |
| 9 | `UWPresetTags.h` | Object preset identifiers | ~62 |
| 10 | `UWModuleTags.h` | Gameplay modules, genre templates | ~64 |
| 11 | `UWQuestTags.h` | Quests, objectives, progression | ~65 |
| 12 | `UWNavigationTags.h` | Spatial zones, navigation, landmarks | ~62 |
| 13 | `UWActionTags.h` | NPC/player action classification | ~87 |
| 14 | `UWStrategyTags.h` | Strategic layer: goals, strategies | ~54 |
| 15 | `UWFactionTags.h` | Factions, reputation, social relationships | ~48 |
| 16 | `UWAffordanceTags.h` | What agents CAN DO with objects (SOMA-inspired) | ~91 |
| 17 | `UWNeedTags.h` | NPC needs hierarchy (Maslow-inspired, utility AI) | ~37 |
| 18 | `UWAudioTags.h` | Surface types, reverb zones, sound categories | ~35 |
| 19 | `UWNetTags.h` | Networking: replication, relevancy, authority | ~18 |
| 20 | `UWAccessibilityTags.h` | Accessibility features (Microsoft/ESA standard) | ~27 |
| 21 | `UWContentRatingTags.h` | Content classification (ESRB/PEGI/IARC) | ~23 |
| 22 | `UWGameModeTags.h` | Game mode configuration | ~30 |
| 23 | `UWUGCTags.h` | User-generated content metadata | ~22 |
| 24 | `UWPhysicsTags.h` | Physics simulation properties (density, friction, thermal, electrical, optical, acoustic, fluid, structural, restitution, aerodynamics, stress) | ~106 |
| 25 | `UWReactionTags.h` | Material interactions/reactions (combustion, corrosion, phase change, weathering, degradation) | ~58 |
| 26 | `UWBiologicalTags.h` | Biological/ecological systems (growth, ecosystem, reproduction, nutrition, population, soil, body plan) | ~76 |
| 27 | `UWEnergyTags.h` | Energy/power systems (energy types, power states, connections, capacity) | ~40 |
| 28 | `UWSpatialTags.h` | Spatial/geometric classification (shape, volume, orientation, connectivity) | ~36 |
| 29 | `UWConstructionTags.h` | Construction/structural engineering (load-bearing, snap points, integrity) | ~35 |
| 30 | `UWCameraTags.h` | Camera/view/rendering (camera modes, post-processing, LOD) | ~30 |
| 31 | `UWAnimationTags.h` | Animation state classification (montage, transitions, IK, locomotion) | ~41 |
| 32 | `UWVFXTags.h` | Visual effects classification (particles, decals, weather FX, screen FX) | ~50 |
| 33 | `UWPersistenceTags.h` | Save/persistence (scope, priority, serialization hints) | ~20 |
| 34 | `UWTutorialTags.h` | Tutorial/onboarding (phases, hints, tooltips) | ~23 |
| 35 | `UWCraftingTags.h` | Crafting/recipe system (workstations, processing chains, quality) | ~36 |
| 36 | `UWTimeTags.h` | Temporal/duration/scheduling classification | ~31 |
| 37 | `UWLogicTags.h` | Logic gates, conditions, triggers, flow control (Redstone/Factorio-style) | ~58 |
| 38 | `UWInformationTags.h` | Information carriers, languages, knowledge domains, access levels | ~47 |
| 39 | `UWProcGenTags.h` | Procedural generation methods, constraints, scope, distribution | ~61 |
| 40 | `UWSocialTags.h` | Deep social simulation: values, personality facets, opinions, status (DF/CK3-inspired) | ~78 |
| **Total** | | | **~2,933** |

---

## 1. UWGameplayTags.h — Core Gameplay

**Path:** `Public/Core/UWGameplayTags.h`
**Existing file — extend with new sections.**

### State.Character — Character Life/Activity States

```
UW.State.Character.Alive
UW.State.Character.Dying
UW.State.Character.Dead
UW.State.Character.Respawning
UW.State.Character.Spawning
UW.State.Character.Spectating
UW.State.Character.Incapacitated
UW.State.Character.Unconscious
UW.State.Character.Invulnerable
UW.State.Character.Intangible
```

### State.Movement — Movement States

```
UW.State.Movement.Idle
UW.State.Movement.Walking
UW.State.Movement.Running
UW.State.Movement.Sprinting
UW.State.Movement.Crouching
UW.State.Movement.Prone
UW.State.Movement.Jumping
UW.State.Movement.Falling
UW.State.Movement.Flying
UW.State.Movement.Swimming
UW.State.Movement.Climbing
UW.State.Movement.Sliding
UW.State.Movement.Dodging
UW.State.Movement.Dashing
UW.State.Movement.Mounted
UW.State.Movement.Grappling
UW.State.Movement.WallRunning
UW.State.Movement.Gliding
UW.State.Movement.Teleporting
UW.State.Movement.Ragdoll
```

### State.Combat — Combat States

```
UW.State.Combat.InCombat
UW.State.Combat.OutOfCombat
UW.State.Combat.Attacking
UW.State.Combat.Blocking
UW.State.Combat.Parrying
UW.State.Combat.Aiming
UW.State.Combat.Reloading
UW.State.Combat.Stunned
UW.State.Combat.Rooted
UW.State.Combat.Silenced
UW.State.Combat.Disarmed
UW.State.Combat.Feared
UW.State.Combat.Charmed
UW.State.Combat.Taunted
UW.State.Combat.Knocked
UW.State.Combat.Bleeding
UW.State.Combat.Burning
UW.State.Combat.Poisoned
UW.State.Combat.Frozen
UW.State.Combat.Shielded
UW.State.Combat.Stealthed
UW.State.Combat.Enraged
UW.State.Combat.Exhausted
```

### State.Primitive — Primitive/Object States

```
UW.State.Primitive.Inactive
UW.State.Primitive.Active
UW.State.Primitive.Disabled
UW.State.Primitive.Locked
UW.State.Primitive.Unlocked
UW.State.Primitive.Open
UW.State.Primitive.Closed
UW.State.Primitive.Broken
UW.State.Primitive.Occupied
UW.State.Primitive.Depleted
UW.State.Primitive.Charging
UW.State.Primitive.Charged
UW.State.Primitive.Triggered
UW.State.Primitive.Cooldown
```

### State.Match — Match/Session States

```
UW.State.Match.WarmUp
UW.State.Match.Countdown
UW.State.Match.InProgress
UW.State.Match.Overtime
UW.State.Match.HalfTime
UW.State.Match.Paused
UW.State.Match.PostMatch
UW.State.Match.Ended
UW.State.Match.Abandoned
```

### State.World — World-Level State Events

```
UW.State.World.Day
UW.State.World.Night
UW.State.World.Dawn
UW.State.World.Dusk
UW.State.World.Storm
UW.State.World.Calm
UW.State.World.Eclipse
UW.State.World.BloodMoon
UW.State.World.Earthquake
UW.State.World.Flooding
UW.State.World.PowerOutage
UW.State.World.Lockdown
UW.State.World.Heatwave
UW.State.World.Blizzard
UW.State.World.VolcanicEruption
UW.State.World.Plague
```

### State.UI — UI Mode States

```
UW.State.UI.InGame
UW.State.UI.Menu
UW.State.UI.Inventory
UW.State.UI.Map
UW.State.UI.Dialog
UW.State.UI.Shop
UW.State.UI.Crafting
UW.State.UI.ScoreBoard
UW.State.UI.Settings
UW.State.UI.Cutscene
UW.State.UI.Loading
```

### Score — Score Event Types

```
UW.Score.Kill
UW.Score.Assist
UW.Score.Death
UW.Score.Suicide
UW.Score.Teamkill
UW.Score.Headshot
UW.Score.MultiKill
UW.Score.KillStreak
UW.Score.FirstBlood
UW.Score.ObjectiveCapture
UW.Score.ObjectiveDefend
UW.Score.FlagCapture
UW.Score.FlagReturn
UW.Score.Objective
UW.Score.Custom
UW.Score.Domination
UW.Score.Revenge
UW.Score.Savior
UW.Score.Shutdown
UW.Score.Comeback
UW.Score.Ace
UW.Score.ClutchWin
UW.Score.LongestKillStreak
```

### Context — Context Modifiers for Score/Events

```
UW.Context.Kill.Headshot
UW.Context.Kill.Teamkill
UW.Context.Kill.FirstBlood
UW.Context.Kill.Revenge
UW.Context.Kill.Backstab
UW.Context.Kill.MidAir
UW.Context.Kill.Melee
UW.Context.Kill.Explosive
UW.Context.Kill.Environmental
UW.Context.Kill.LongRange
UW.Context.Kill.NoScope
UW.Context.Kill.Collateral
UW.Context.Kill.Wallbang
UW.Context.Kill.WhileBlind
UW.Context.Kill.FinalBlow
UW.Context.Kill.Execution
```

### Slot — Equipment Slots

```
UW.Slot.MainHand
UW.Slot.OffHand
UW.Slot.TwoHanded
UW.Slot.Head
UW.Slot.Face
UW.Slot.Neck
UW.Slot.Shoulders
UW.Slot.Chest
UW.Slot.Back
UW.Slot.Arms
UW.Slot.Hands
UW.Slot.Waist
UW.Slot.Legs
UW.Slot.Feet
UW.Slot.Ring1
UW.Slot.Ring2
UW.Slot.Accessory1
UW.Slot.Accessory2
UW.Slot.Ammo
UW.Slot.Mount
UW.Slot.Companion
UW.Slot.Cosmetic.Hat
UW.Slot.Cosmetic.Cape
UW.Slot.Cosmetic.Emote
UW.Slot.Cosmetic.Trail
```

### Damage — Damage Types

```
UW.Damage.Physical
UW.Damage.Physical.Slash
UW.Damage.Physical.Pierce
UW.Damage.Physical.Blunt
UW.Damage.Fire
UW.Damage.Ice
UW.Damage.Lightning
UW.Damage.Poison
UW.Damage.Bleed
UW.Damage.Holy
UW.Damage.Dark
UW.Damage.Arcane
UW.Damage.Nature
UW.Damage.Psychic
UW.Damage.Sonic
UW.Damage.Fall
UW.Damage.Drowning
UW.Damage.Suffocation
UW.Damage.Radiation
UW.Damage.Explosive
UW.Damage.Energy
UW.Damage.Environment
UW.Damage.Environment.Lava
UW.Damage.Environment.Spike
UW.Damage.Environment.Crush
UW.Damage.Environment.Void
UW.Damage.True
```

### Modifier — Modifier Operations

```
UW.Modifier.Op.Additive
UW.Modifier.Op.Multiplicative
UW.Modifier.Op.Override
UW.Modifier.Op.Divisive
UW.Modifier.Op.Maximum
UW.Modifier.Op.Minimum
```

### Modifier.Source — What Applied the Modifier

```
UW.Modifier.Source.Ability
UW.Modifier.Source.Item
UW.Modifier.Source.Buff
UW.Modifier.Source.Environment
UW.Modifier.Source.Passive
UW.Modifier.Source.Aura
```

### Team — Team Identifiers

```
UW.Team.None
UW.Team.Spectator
UW.Team.Team1
UW.Team.Team2
UW.Team.Team3
UW.Team.Team4
UW.Team.FFA
UW.Team.Neutral
UW.Team.Hostile
UW.Team.Friendly
```

### Input — Input Context Tags

```
UW.Input.Action.Move
UW.Input.Action.Look
UW.Input.Action.Jump
UW.Input.Action.Crouch
UW.Input.Action.Sprint
UW.Input.Action.Interact
UW.Input.Action.PrimaryFire
UW.Input.Action.SecondaryFire
UW.Input.Action.Reload
UW.Input.Action.Aim
UW.Input.Action.Ability1
UW.Input.Action.Ability2
UW.Input.Action.Ability3
UW.Input.Action.Ability4
UW.Input.Action.Ultimate
UW.Input.Action.UseItem
UW.Input.Action.DropItem
UW.Input.Action.ToggleMap
UW.Input.Action.ToggleInventory
UW.Input.Action.Emote
UW.Input.Action.Ping
UW.Input.Action.Chat
```

---

## 2. UWTaxonomyTags.h — Object Classification

**Path:** `Public/Taxonomy/UWTaxonomyTags.h`
**Existing file — extend with genre-expansion categories and additional domains.**

### Category.Natural — Natural World Objects

```
UW.Taxonomy.Category.Natural.Vegetation.Tree
UW.Taxonomy.Category.Natural.Vegetation.Bush
UW.Taxonomy.Category.Natural.Vegetation.Flower
UW.Taxonomy.Category.Natural.Vegetation.Grass
UW.Taxonomy.Category.Natural.Vegetation.Vine
UW.Taxonomy.Category.Natural.Vegetation.Mushroom
UW.Taxonomy.Category.Natural.Vegetation.Moss
UW.Taxonomy.Category.Natural.Vegetation.Crop
UW.Taxonomy.Category.Natural.Vegetation.Seaweed
UW.Taxonomy.Category.Natural.Vegetation.DeadTree

UW.Taxonomy.Category.Natural.Rock.Boulder
UW.Taxonomy.Category.Natural.Rock.Cliff
UW.Taxonomy.Category.Natural.Rock.Pebble
UW.Taxonomy.Category.Natural.Rock.Stalagmite
UW.Taxonomy.Category.Natural.Rock.Crystal
UW.Taxonomy.Category.Natural.Rock.Ore

UW.Taxonomy.Category.Natural.Water.Pond
UW.Taxonomy.Category.Natural.Water.River
UW.Taxonomy.Category.Natural.Water.Lake
UW.Taxonomy.Category.Natural.Water.Waterfall
UW.Taxonomy.Category.Natural.Water.Spring
UW.Taxonomy.Category.Natural.Water.Well
UW.Taxonomy.Category.Natural.Water.Ocean

UW.Taxonomy.Category.Natural.Terrain.Ground
UW.Taxonomy.Category.Natural.Terrain.Hill
UW.Taxonomy.Category.Natural.Terrain.Cave
UW.Taxonomy.Category.Natural.Terrain.Cliff
UW.Taxonomy.Category.Natural.Terrain.Sand
UW.Taxonomy.Category.Natural.Terrain.Snow
UW.Taxonomy.Category.Natural.Terrain.Mud
UW.Taxonomy.Category.Natural.Terrain.Lava
```

### Category.Structure — Structural Elements

```
UW.Taxonomy.Category.Structure.Wall
UW.Taxonomy.Category.Structure.Floor
UW.Taxonomy.Category.Structure.Ceiling
UW.Taxonomy.Category.Structure.Pillar
UW.Taxonomy.Category.Structure.Stairs
UW.Taxonomy.Category.Structure.Door
UW.Taxonomy.Category.Structure.Window
UW.Taxonomy.Category.Structure.Fence
UW.Taxonomy.Category.Structure.Bridge
UW.Taxonomy.Category.Structure.Arch
UW.Taxonomy.Category.Structure.Roof
UW.Taxonomy.Category.Structure.Gate
UW.Taxonomy.Category.Structure.Tower
UW.Taxonomy.Category.Structure.Ramp
UW.Taxonomy.Category.Structure.Ladder
UW.Taxonomy.Category.Structure.Balcony
UW.Taxonomy.Category.Structure.Chimney
UW.Taxonomy.Category.Structure.Drain
UW.Taxonomy.Category.Structure.Elevator
UW.Taxonomy.Category.Structure.Platform
```

### Category.Furniture — Furnishings

```
UW.Taxonomy.Category.Furniture.Chair
UW.Taxonomy.Category.Furniture.Table
UW.Taxonomy.Category.Furniture.Bed
UW.Taxonomy.Category.Furniture.Shelf
UW.Taxonomy.Category.Furniture.Cabinet
UW.Taxonomy.Category.Furniture.Chest
UW.Taxonomy.Category.Furniture.Bench
UW.Taxonomy.Category.Furniture.Desk
UW.Taxonomy.Category.Furniture.Throne
UW.Taxonomy.Category.Furniture.Wardrobe
UW.Taxonomy.Category.Furniture.Mirror
UW.Taxonomy.Category.Furniture.Rug
UW.Taxonomy.Category.Furniture.Curtain
UW.Taxonomy.Category.Furniture.Counter
UW.Taxonomy.Category.Furniture.Stool
UW.Taxonomy.Category.Furniture.Hammock
UW.Taxonomy.Category.Furniture.Altar
```

### Category.Prop — Interactive/Decorative Props

```
UW.Taxonomy.Category.Prop.Container
UW.Taxonomy.Category.Prop.Barrel
UW.Taxonomy.Category.Prop.Crate
UW.Taxonomy.Category.Prop.Pot
UW.Taxonomy.Category.Prop.Weapon
UW.Taxonomy.Category.Prop.Tool
UW.Taxonomy.Category.Prop.Food
UW.Taxonomy.Category.Prop.Book
UW.Taxonomy.Category.Prop.Candle
UW.Taxonomy.Category.Prop.Lantern
UW.Taxonomy.Category.Prop.Sign
UW.Taxonomy.Category.Prop.Flag
UW.Taxonomy.Category.Prop.Banner
UW.Taxonomy.Category.Prop.Statue
UW.Taxonomy.Category.Prop.Painting
UW.Taxonomy.Category.Prop.Trophy
UW.Taxonomy.Category.Prop.Clock
UW.Taxonomy.Category.Prop.Globe
UW.Taxonomy.Category.Prop.Map
UW.Taxonomy.Category.Prop.Rope
UW.Taxonomy.Category.Prop.Chain
UW.Taxonomy.Category.Prop.Bag
UW.Taxonomy.Category.Prop.Sack
UW.Taxonomy.Category.Prop.Urn
UW.Taxonomy.Category.Prop.Coin
UW.Taxonomy.Category.Prop.Key
UW.Taxonomy.Category.Prop.Scroll
UW.Taxonomy.Category.Prop.Potion
UW.Taxonomy.Category.Prop.Gem
UW.Taxonomy.Category.Prop.Skull
UW.Taxonomy.Category.Prop.Instrument
UW.Taxonomy.Category.Prop.Toy
```

### Category.Mechanical — Mechanical/Interactive Mechanisms

```
UW.Taxonomy.Category.Mechanical.Lever
UW.Taxonomy.Category.Mechanical.Button
UW.Taxonomy.Category.Mechanical.Wheel
UW.Taxonomy.Category.Mechanical.Gear
UW.Taxonomy.Category.Mechanical.Pipe
UW.Taxonomy.Category.Mechanical.Valve
UW.Taxonomy.Category.Mechanical.Piston
UW.Taxonomy.Category.Mechanical.Pulley
UW.Taxonomy.Category.Mechanical.Conveyor
UW.Taxonomy.Category.Mechanical.Trap
UW.Taxonomy.Category.Mechanical.Turret
UW.Taxonomy.Category.Mechanical.Dispenser
UW.Taxonomy.Category.Mechanical.Terminal
UW.Taxonomy.Category.Mechanical.Switch
UW.Taxonomy.Category.Mechanical.PressurePlate
```

### Category.Lighting — Light-Emitting Objects

```
UW.Taxonomy.Category.Lighting.Lamp
UW.Taxonomy.Category.Lighting.Torch
UW.Taxonomy.Category.Lighting.Chandelier
UW.Taxonomy.Category.Lighting.Fireplace
UW.Taxonomy.Category.Lighting.Campfire
UW.Taxonomy.Category.Lighting.Brazier
UW.Taxonomy.Category.Lighting.Sconce
UW.Taxonomy.Category.Lighting.Streetlight
UW.Taxonomy.Category.Lighting.Spotlight
UW.Taxonomy.Category.Lighting.Neon
UW.Taxonomy.Category.Lighting.Candelabra
```

### Category.Vehicle — Vehicles/Transport

```
UW.Taxonomy.Category.Vehicle.Cart
UW.Taxonomy.Category.Vehicle.Boat
UW.Taxonomy.Category.Vehicle.Wagon
UW.Taxonomy.Category.Vehicle.Ship
UW.Taxonomy.Category.Vehicle.Raft
UW.Taxonomy.Category.Vehicle.Car
UW.Taxonomy.Category.Vehicle.Truck
UW.Taxonomy.Category.Vehicle.Motorcycle
UW.Taxonomy.Category.Vehicle.Tank
UW.Taxonomy.Category.Vehicle.Helicopter
UW.Taxonomy.Category.Vehicle.Aircraft
UW.Taxonomy.Category.Vehicle.Spaceship
UW.Taxonomy.Category.Vehicle.Mech
UW.Taxonomy.Category.Vehicle.Horse
UW.Taxonomy.Category.Vehicle.Bicycle
UW.Taxonomy.Category.Vehicle.Train
```

### Category.Creature — NPCs/Fauna

```
UW.Taxonomy.Category.Creature.Humanoid
UW.Taxonomy.Category.Creature.Animal.Domestic
UW.Taxonomy.Category.Creature.Animal.Wild
UW.Taxonomy.Category.Creature.Animal.Bird
UW.Taxonomy.Category.Creature.Animal.Fish
UW.Taxonomy.Category.Creature.Animal.Insect
UW.Taxonomy.Category.Creature.Monster.Undead
UW.Taxonomy.Category.Creature.Monster.Beast
UW.Taxonomy.Category.Creature.Monster.Demon
UW.Taxonomy.Category.Creature.Monster.Dragon
UW.Taxonomy.Category.Creature.Monster.Elemental
UW.Taxonomy.Category.Creature.Monster.Golem
UW.Taxonomy.Category.Creature.Monster.Spirit
UW.Taxonomy.Category.Creature.Robot
UW.Taxonomy.Category.Creature.Alien
```

### Category.Weapon — Weapon Classification

```
UW.Taxonomy.Category.Weapon.Sword
UW.Taxonomy.Category.Weapon.Axe
UW.Taxonomy.Category.Weapon.Mace
UW.Taxonomy.Category.Weapon.Hammer
UW.Taxonomy.Category.Weapon.Spear
UW.Taxonomy.Category.Weapon.Dagger
UW.Taxonomy.Category.Weapon.Staff
UW.Taxonomy.Category.Weapon.Bow
UW.Taxonomy.Category.Weapon.Crossbow
UW.Taxonomy.Category.Weapon.Wand
UW.Taxonomy.Category.Weapon.Shield
UW.Taxonomy.Category.Weapon.Pistol
UW.Taxonomy.Category.Weapon.Rifle
UW.Taxonomy.Category.Weapon.Shotgun
UW.Taxonomy.Category.Weapon.SMG
UW.Taxonomy.Category.Weapon.Sniper
UW.Taxonomy.Category.Weapon.RocketLauncher
UW.Taxonomy.Category.Weapon.Grenade
UW.Taxonomy.Category.Weapon.Mine
UW.Taxonomy.Category.Weapon.Turret
UW.Taxonomy.Category.Weapon.Flamethrower
UW.Taxonomy.Category.Weapon.Whip
```

### Category.Clothing — Wearable Classification

```
UW.Taxonomy.Category.Clothing.Helmet
UW.Taxonomy.Category.Clothing.Hat
UW.Taxonomy.Category.Clothing.Mask
UW.Taxonomy.Category.Clothing.Chestplate
UW.Taxonomy.Category.Clothing.Robe
UW.Taxonomy.Category.Clothing.Shirt
UW.Taxonomy.Category.Clothing.Gloves
UW.Taxonomy.Category.Clothing.Gauntlets
UW.Taxonomy.Category.Clothing.Pants
UW.Taxonomy.Category.Clothing.Leggings
UW.Taxonomy.Category.Clothing.Boots
UW.Taxonomy.Category.Clothing.Sandals
UW.Taxonomy.Category.Clothing.Cape
UW.Taxonomy.Category.Clothing.Belt
UW.Taxonomy.Category.Clothing.Ring
UW.Taxonomy.Category.Clothing.Amulet
UW.Taxonomy.Category.Clothing.Crown
UW.Taxonomy.Category.Clothing.Backpack
```

### Category.Consumable — Consumable Items

```
UW.Taxonomy.Category.Consumable.Food.Fruit
UW.Taxonomy.Category.Consumable.Food.Meat
UW.Taxonomy.Category.Consumable.Food.Bread
UW.Taxonomy.Category.Consumable.Food.Cooked
UW.Taxonomy.Category.Consumable.Food.Raw
UW.Taxonomy.Category.Consumable.Drink.Water
UW.Taxonomy.Category.Consumable.Drink.Ale
UW.Taxonomy.Category.Consumable.Drink.Potion
UW.Taxonomy.Category.Consumable.Medicine
UW.Taxonomy.Category.Consumable.Poison
UW.Taxonomy.Category.Consumable.Scroll
UW.Taxonomy.Category.Consumable.Grenade
UW.Taxonomy.Category.Consumable.Ammo
```

### Category.Resource — Crafting/Building Resources

```
UW.Taxonomy.Category.Resource.Wood
UW.Taxonomy.Category.Resource.Stone
UW.Taxonomy.Category.Resource.Metal.Iron
UW.Taxonomy.Category.Resource.Metal.Gold
UW.Taxonomy.Category.Resource.Metal.Silver
UW.Taxonomy.Category.Resource.Metal.Copper
UW.Taxonomy.Category.Resource.Fabric
UW.Taxonomy.Category.Resource.Leather
UW.Taxonomy.Category.Resource.Crystal
UW.Taxonomy.Category.Resource.Herb
UW.Taxonomy.Category.Resource.Bone
UW.Taxonomy.Category.Resource.Fuel
UW.Taxonomy.Category.Resource.Electronics
```

### Category.Effect — Visual/Audio Effects

```
UW.Taxonomy.Category.Effect.Particle
UW.Taxonomy.Category.Effect.Decal
UW.Taxonomy.Category.Effect.Fog
UW.Taxonomy.Category.Effect.Smoke
UW.Taxonomy.Category.Effect.Fire
UW.Taxonomy.Category.Effect.Water
UW.Taxonomy.Category.Effect.Magic
UW.Taxonomy.Category.Effect.Explosion
UW.Taxonomy.Category.Effect.Weather
UW.Taxonomy.Category.Effect.Audio
```

### Taxonomy.Material — Material Composition

```
UW.Taxonomy.Material.Wood
UW.Taxonomy.Material.Stone
UW.Taxonomy.Material.Metal
UW.Taxonomy.Material.Glass
UW.Taxonomy.Material.Fabric
UW.Taxonomy.Material.Crystal
UW.Taxonomy.Material.Bone
UW.Taxonomy.Material.Ice
UW.Taxonomy.Material.Leather
UW.Taxonomy.Material.Ceramic
UW.Taxonomy.Material.Plastic
UW.Taxonomy.Material.Rubber
UW.Taxonomy.Material.Concrete
UW.Taxonomy.Material.Paper
UW.Taxonomy.Material.Organic
UW.Taxonomy.Material.Liquid
UW.Taxonomy.Material.Energy
UW.Taxonomy.Material.Composite
UW.Taxonomy.Material.Sand
UW.Taxonomy.Material.Clay
UW.Taxonomy.Material.Wax
UW.Taxonomy.Material.Obsidian
UW.Taxonomy.Material.Marble
```

### Taxonomy.Function — Functional Classification

```
UW.Taxonomy.Function.Destructible
UW.Taxonomy.Function.Interactable
UW.Taxonomy.Function.Container
UW.Taxonomy.Function.Climbable
UW.Taxonomy.Function.Sittable
UW.Taxonomy.Function.LightSource
UW.Taxonomy.Function.Physics
UW.Taxonomy.Function.Hazard
UW.Taxonomy.Function.Pickup
UW.Taxonomy.Function.Blocking
UW.Taxonomy.Function.Decoration
UW.Taxonomy.Function.Switch
UW.Taxonomy.Function.Door
UW.Taxonomy.Function.Platform
UW.Taxonomy.Function.Spawner
UW.Taxonomy.Function.Teleporter
UW.Taxonomy.Function.Trigger
UW.Taxonomy.Function.Waypoint
UW.Taxonomy.Function.CoverPoint
UW.Taxonomy.Function.Mountable
UW.Taxonomy.Function.Readable
UW.Taxonomy.Function.Stackable
UW.Taxonomy.Function.Craftable
UW.Taxonomy.Function.Lockable
UW.Taxonomy.Function.Pushable
UW.Taxonomy.Function.Throwable
```

### Taxonomy.Size — Size Classification

```
UW.Taxonomy.Size.Tiny
UW.Taxonomy.Size.Small
UW.Taxonomy.Size.Medium
UW.Taxonomy.Size.Large
UW.Taxonomy.Size.Huge
UW.Taxonomy.Size.Colossal
```

### Taxonomy.Style — Visual/Genre Style

```
UW.Taxonomy.Style.Medieval
UW.Taxonomy.Style.Fantasy
UW.Taxonomy.Style.Modern
UW.Taxonomy.Style.SciFi
UW.Taxonomy.Style.Steampunk
UW.Taxonomy.Style.PostApocalyptic
UW.Taxonomy.Style.Horror
UW.Taxonomy.Style.Gothic
UW.Taxonomy.Style.Industrial
UW.Taxonomy.Style.Asian
UW.Taxonomy.Style.Egyptian
UW.Taxonomy.Style.Roman
UW.Taxonomy.Style.Viking
UW.Taxonomy.Style.Tribal
UW.Taxonomy.Style.Cyberpunk
UW.Taxonomy.Style.Western
UW.Taxonomy.Style.Underwater
UW.Taxonomy.Style.Alien
UW.Taxonomy.Style.Cartoon
UW.Taxonomy.Style.Realistic
```

### Taxonomy.Condition — Object Condition

```
UW.Taxonomy.Condition.Pristine
UW.Taxonomy.Condition.Good
UW.Taxonomy.Condition.Worn
UW.Taxonomy.Condition.Damaged
UW.Taxonomy.Condition.Ruined
UW.Taxonomy.Condition.Rusted
UW.Taxonomy.Condition.Overgrown
UW.Taxonomy.Condition.Frozen
UW.Taxonomy.Condition.Burning
UW.Taxonomy.Condition.Waterlogged
```

### Taxonomy.Rarity — Item Rarity Tier

```
UW.Taxonomy.Rarity.Common
UW.Taxonomy.Rarity.Uncommon
UW.Taxonomy.Rarity.Rare
UW.Taxonomy.Rarity.Epic
UW.Taxonomy.Rarity.Legendary
UW.Taxonomy.Rarity.Mythic
UW.Taxonomy.Rarity.Unique
```

---

## 3. UWPropertyTags.h — Object Behavioral Properties

**Path:** `Public/Taxonomy/UWPropertyTags.h`
**NEW file. Describes what objects DO, not what they ARE.**

### Property.Physical — Physics Behavior

```
UW.Property.Physical.Breakable
UW.Property.Physical.Holdable
UW.Property.Physical.Heavy
UW.Property.Physical.Light
UW.Property.Physical.Climbable
UW.Property.Physical.Movable
UW.Property.Physical.Fixed
UW.Property.Physical.Floating
UW.Property.Physical.Elastic
UW.Property.Physical.Fragile
UW.Property.Physical.Durable
UW.Property.Physical.Buoyant
UW.Property.Physical.Magnetic
UW.Property.Physical.Sticky
UW.Property.Physical.Slippery
UW.Property.Physical.Rigid
UW.Property.Physical.Flexible
UW.Property.Physical.Compressible
UW.Property.Physical.Hollow
UW.Property.Physical.Solid
UW.Property.Physical.Porous
UW.Property.Physical.Waterproof
UW.Property.Physical.Airtight
```

> **Note:** For detailed simulation-level physics properties (density, friction, thermal, electrical, etc.), see section 24: `UWPhysicsTags.h`.

### Property.Inventory — Inventory Behavior

```
UW.Property.Inventory.Pickable
UW.Property.Inventory.Stackable
UW.Property.Inventory.Consumable
UW.Property.Inventory.Equippable
UW.Property.Inventory.QuestItem
UW.Property.Inventory.KeyItem
UW.Property.Inventory.Craftable
UW.Property.Inventory.CraftMaterial
UW.Property.Inventory.Droppable
UW.Property.Inventory.Tradeable
UW.Property.Inventory.Unique
UW.Property.Inventory.Upgradeable
UW.Property.Inventory.Rechargeable
UW.Property.Inventory.Perishable
```

### Property.Combat — Combat Behavior

```
UW.Property.Combat.Weapon
UW.Property.Combat.Weapon.Melee
UW.Property.Combat.Weapon.Ranged
UW.Property.Combat.Throwable
UW.Property.Combat.Explosive
UW.Property.Combat.Shield
UW.Property.Combat.Ammo
UW.Property.Combat.Armor
UW.Property.Combat.Trap
UW.Property.Combat.Turret
UW.Property.Combat.Deployable
UW.Property.Combat.AreaDenial
```

### Property.Economy — Trade/Value Behavior

```
UW.Property.Economy.Sellable
UW.Property.Economy.Valuable
UW.Property.Economy.Cheap
UW.Property.Economy.Tradeable
UW.Property.Economy.Currency
UW.Property.Economy.Rare
UW.Property.Economy.Stolen
UW.Property.Economy.Contraband
```

### Property.Social — Social Interaction Behavior

```
UW.Property.Social.Sittable
UW.Property.Social.Sleepable
UW.Property.Social.Readable
UW.Property.Social.Playable
UW.Property.Social.Decorative
UW.Property.Social.Openable
UW.Property.Social.Lockable
UW.Property.Social.Container
UW.Property.Social.Drinkable
UW.Property.Social.Musical
UW.Property.Social.Writable
UW.Property.Social.Examinable
UW.Property.Social.Pettable
```

### Property.Environment — Environmental Behavior

```
UW.Property.Environment.LightSource
UW.Property.Environment.HeatSource
UW.Property.Environment.ColdSource
UW.Property.Environment.WaterSource
UW.Property.Environment.Hazardous
UW.Property.Environment.Cover
UW.Property.Environment.Destructible
UW.Property.Environment.Climbable
UW.Property.Environment.Flammable
UW.Property.Environment.Conductive
UW.Property.Environment.Radioactive
UW.Property.Environment.Shelter
UW.Property.Environment.Growable
UW.Property.Environment.Harvestable
```

### Property.Visual — Visual/Perception Hints (for AI)

```
UW.Property.Visual.Shiny
UW.Property.Visual.Glowing
UW.Property.Visual.Transparent
UW.Property.Visual.Animated
UW.Property.Visual.Large
UW.Property.Visual.Small
UW.Property.Visual.Camouflaged
UW.Property.Visual.Colorful
UW.Property.Visual.Dark
UW.Property.Visual.Pulsing
UW.Property.Visual.Emissive
```

### Property.Material — Material Composition (for sound/FX)

```
UW.Property.Material.Wood
UW.Property.Material.Metal
UW.Property.Material.Stone
UW.Property.Material.Glass
UW.Property.Material.Ceramic
UW.Property.Material.Fabric
UW.Property.Material.Organic
UW.Property.Material.Plastic
UW.Property.Material.Crystal
UW.Property.Material.Liquid
UW.Property.Material.Leather
UW.Property.Material.Paper
UW.Property.Material.Ice
UW.Property.Material.Energy
```

### Property.Audio — Sound Behavior

```
UW.Property.Audio.Loud
UW.Property.Audio.Quiet
UW.Property.Audio.Ambient
UW.Property.Audio.Musical
UW.Property.Audio.Alarming
UW.Property.Audio.Rhythmic
```

---

## 4. UWSignalTags.h — Signal Bus Events

**Path:** `Public/Core/UWSignalTags.h`
**NEW file. All Signal Bus event tags.**

### Signal.Combat — Combat Events

```
UW.Signal.Combat.Damage
UW.Signal.Combat.Kill
UW.Signal.Combat.Death
UW.Signal.Combat.Heal
UW.Signal.Combat.Revive
UW.Signal.Combat.AbilityUsed
UW.Signal.Combat.AbilityEnded
UW.Signal.Combat.ShieldBroken
UW.Signal.Combat.ShieldActivated
UW.Signal.Combat.CriticalHit
UW.Signal.Combat.Blocked
UW.Signal.Combat.Parried
UW.Signal.Combat.Dodged
UW.Signal.Combat.Missed
UW.Signal.Combat.WeaponSwapped
UW.Signal.Combat.ReloadStarted
UW.Signal.Combat.ReloadComplete
UW.Signal.Combat.OutOfAmmo
UW.Signal.Combat.Combo
UW.Signal.Combat.Finisher
```

### Signal.Inventory — Inventory Events

```
UW.Signal.Inventory.ItemAdded
UW.Signal.Inventory.ItemRemoved
UW.Signal.Inventory.ItemEquipped
UW.Signal.Inventory.ItemUnequipped
UW.Signal.Inventory.ItemUsed
UW.Signal.Inventory.ItemDropped
UW.Signal.Inventory.ItemCrafted
UW.Signal.Inventory.ItemUpgraded
UW.Signal.Inventory.ItemBroken
UW.Signal.Inventory.ItemRepaired
UW.Signal.Inventory.InventoryFull
UW.Signal.Inventory.LootCollected
```

### Signal.Scoring — Scoring Events

```
UW.Signal.Scoring.ScoreChanged
UW.Signal.Scoring.LeaderChanged
UW.Signal.Scoring.ObjectiveComplete
UW.Signal.Scoring.WinCondition
UW.Signal.Scoring.MilestoneReached
UW.Signal.Scoring.BountyPlaced
UW.Signal.Scoring.BountyClaimed
```

### Signal.Quest — Quest Events

```
UW.Signal.Quest.QuestStarted
UW.Signal.Quest.QuestComplete
UW.Signal.Quest.QuestFailed
UW.Signal.Quest.QuestAbandoned
UW.Signal.Quest.ObjectiveProgress
UW.Signal.Quest.ObjectiveComplete
UW.Signal.Quest.QuestDiscovered
UW.Signal.Quest.QuestUpdated
UW.Signal.Quest.DialogStarted
UW.Signal.Quest.DialogChoice
UW.Signal.Quest.DialogEnded
```

### Signal.Movement — Movement Events

```
UW.Signal.Movement.ZoneEntered
UW.Signal.Movement.ZoneLeft
UW.Signal.Movement.Teleported
UW.Signal.Movement.Launched
UW.Signal.Movement.Mounted
UW.Signal.Movement.Dismounted
UW.Signal.Movement.Landed
UW.Signal.Movement.FallDamage
UW.Signal.Movement.StaminaDepleted
UW.Signal.Movement.StaminaRecovered
UW.Signal.Movement.SpeedChanged
UW.Signal.Movement.PathBlocked
UW.Signal.Movement.EnteredWater
UW.Signal.Movement.ExitedWater
```

### Signal.Interaction — Interaction Events

```
UW.Signal.Interaction.Started
UW.Signal.Interaction.Complete
UW.Signal.Interaction.Cancelled
UW.Signal.Interaction.ChoiceMade
UW.Signal.Interaction.Unlocked
UW.Signal.Interaction.Locked
UW.Signal.Interaction.Examined
UW.Signal.Interaction.Activated
UW.Signal.Interaction.Deactivated
```

### Signal.Environment — Environment Events

```
UW.Signal.Environment.SwitchToggled
UW.Signal.Environment.DoorOpened
UW.Signal.Environment.DoorClosed
UW.Signal.Environment.DoorLocked
UW.Signal.Environment.DoorUnlocked
UW.Signal.Environment.TimerExpired
UW.Signal.Environment.SpawnerTriggered
UW.Signal.Environment.ObjectDestroyed
UW.Signal.Environment.ObjectSpawned
UW.Signal.Environment.TrapTriggered
UW.Signal.Environment.ExplosionOccurred
UW.Signal.Environment.WeatherChanged
UW.Signal.Environment.TimeOfDayChanged
UW.Signal.Environment.LightToggled
UW.Signal.Environment.FireStarted
UW.Signal.Environment.FireExtinguished
UW.Signal.Environment.FloodStarted
UW.Signal.Environment.StructureCollapsed
```

### Signal.Social — Social Events

```
UW.Signal.Social.ChatMessage
UW.Signal.Social.EmotePlayed
UW.Signal.Social.TradeStarted
UW.Signal.Social.TradeComplete
UW.Signal.Social.TradeCancelled
UW.Signal.Social.GroupJoined
UW.Signal.Social.GroupLeft
UW.Signal.Social.GroupCreated
UW.Signal.Social.GroupDisbanded
UW.Signal.Social.FriendAdded
UW.Signal.Social.FriendRemoved
UW.Signal.Social.VoiceStarted
UW.Signal.Social.VoiceStopped
UW.Signal.Social.PingSent
UW.Signal.Social.GiftSent
UW.Signal.Social.Applauded
```

### Signal.AI — AI NPC Events

```
UW.Signal.AI.ThreatDetected
UW.Signal.AI.ThreatLost
UW.Signal.AI.ObjectDiscovered
UW.Signal.AI.GoalChanged
UW.Signal.AI.BrainSwitched
UW.Signal.AI.MemoryFormed
UW.Signal.AI.ActionDecided
UW.Signal.AI.StrategyChanged
UW.Signal.AI.SLMFallback
UW.Signal.AI.SLMResponse
UW.Signal.AI.LLMRequest
UW.Signal.AI.LLMResponse
UW.Signal.AI.LLMFailed
UW.Signal.AI.PatrolCompleted
UW.Signal.AI.AlertStateChanged
UW.Signal.AI.TargetChanged
UW.Signal.AI.MoodChanged
UW.Signal.AI.RelationshipChanged
```

### Signal.Match — Match Lifecycle Events

```
UW.Signal.Match.MatchCreated
UW.Signal.Match.MatchStarted
UW.Signal.Match.PhaseChanged
UW.Signal.Match.MatchEnded
UW.Signal.Match.MatchAbandoned
UW.Signal.Match.PlayerJoined
UW.Signal.Match.PlayerLeft
UW.Signal.Match.PlayerReady
UW.Signal.Match.TeamChanged
UW.Signal.Match.RoundStarted
UW.Signal.Match.RoundEnded
UW.Signal.Match.OvertimeStarted
UW.Signal.Match.SuddenDeath
UW.Signal.Match.VoteStarted
UW.Signal.Match.VoteEnded
```

### Signal.Economy — Economy Events

```
UW.Signal.Economy.CurrencyChanged
UW.Signal.Economy.PurchaseMade
UW.Signal.Economy.SaleCompleted
UW.Signal.Economy.TradeComplete
UW.Signal.Economy.AuctionStarted
UW.Signal.Economy.AuctionBid
UW.Signal.Economy.AuctionEnded
UW.Signal.Economy.PriceChanged
UW.Signal.Economy.RewardGranted
UW.Signal.Economy.TaxCollected
```

### Signal.Progression — Progression Events

```
UW.Signal.Progression.XPGained
UW.Signal.Progression.LevelUp
UW.Signal.Progression.SkillUnlocked
UW.Signal.Progression.SkillUpgraded
UW.Signal.Progression.AchievementEarned
UW.Signal.Progression.AchievementProgress
UW.Signal.Progression.TitleEarned
UW.Signal.Progression.ReputationChanged
UW.Signal.Progression.RecipeUnlocked
UW.Signal.Progression.AreaDiscovered
UW.Signal.Progression.LoreDiscovered
```

### Signal.Vehicle — Vehicle Events

```
UW.Signal.Vehicle.Entered
UW.Signal.Vehicle.Exited
UW.Signal.Vehicle.Destroyed
UW.Signal.Vehicle.DamageTaken
UW.Signal.Vehicle.FuelDepleted
UW.Signal.Vehicle.Repaired
UW.Signal.Vehicle.Boosted
```

### Signal.Building — Construction/Building Events

```
UW.Signal.Building.PlacementStarted
UW.Signal.Building.PlacementComplete
UW.Signal.Building.Demolished
UW.Signal.Building.Upgraded
UW.Signal.Building.Repaired
UW.Signal.Building.BlueprintUnlocked
```

### Signal.Survival — Survival Mechanic Events

```
UW.Signal.Survival.HungerChanged
UW.Signal.Survival.ThirstChanged
UW.Signal.Survival.TemperatureChanged
UW.Signal.Survival.HungerCritical
UW.Signal.Survival.ThirstCritical
UW.Signal.Survival.Hypothermia
UW.Signal.Survival.Overheating
UW.Signal.Survival.RestNeeded
UW.Signal.Survival.Rested
UW.Signal.Survival.DiseaseContracted
UW.Signal.Survival.DiseaseCured
```

---

## 5. UWAITags.h — AI NPC Cognition

**Path:** `Public/AI/UWAITags.h`
**NEW file. Lives in UEWorldsCore (SDK-side) so AI plugin and gameplay code can reference.**

### Brain — Brain Module Identifiers

```
UW.Brain.Combat
UW.Brain.Guardian
UW.Brain.Social
UW.Brain.Explorer
UW.Brain.Merchant
UW.Brain.Tester
UW.Brain.Farmer
UW.Brain.Builder
UW.Brain.Healer
UW.Brain.Thief
UW.Brain.Hunter
UW.Brain.Patrol
UW.Brain.Companion
UW.Brain.Civilian
UW.Brain.Boss
UW.Brain.Minion
UW.Brain.Custom
```

### AI.Emotion — NPC Emotional States

```
UW.AI.Emotion.Neutral
UW.AI.Emotion.Happy
UW.AI.Emotion.Sad
UW.AI.Emotion.Angry
UW.AI.Emotion.Afraid
UW.AI.Emotion.Surprised
UW.AI.Emotion.Disgusted
UW.AI.Emotion.Curious
UW.AI.Emotion.Bored
UW.AI.Emotion.Excited
UW.AI.Emotion.Anxious
UW.AI.Emotion.Confident
UW.AI.Emotion.Desperate
UW.AI.Emotion.Grateful
UW.AI.Emotion.Jealous
UW.AI.Emotion.Proud
UW.AI.Emotion.Ashamed
UW.AI.Emotion.Suspicious
UW.AI.Emotion.Amused
UW.AI.Emotion.Nostalgic
```

### AI.Disposition — NPC Attitude Toward Player/Others

```
UW.AI.Disposition.Friendly
UW.AI.Disposition.Neutral
UW.AI.Disposition.Unfriendly
UW.AI.Disposition.Hostile
UW.AI.Disposition.Fearful
UW.AI.Disposition.Adoring
UW.AI.Disposition.Respectful
UW.AI.Disposition.Contemptuous
UW.AI.Disposition.Indifferent
UW.AI.Disposition.Cautious
UW.AI.Disposition.Trusting
UW.AI.Disposition.Distrusting
UW.AI.Disposition.Loyal
UW.AI.Disposition.Treacherous
```

### AI.Role — NPC Social/Functional Role

```
UW.AI.Role.Merchant
UW.AI.Role.Guard
UW.AI.Role.Innkeeper
UW.AI.Role.Blacksmith
UW.AI.Role.Healer
UW.AI.Role.QuestGiver
UW.AI.Role.Farmer
UW.AI.Role.Noble
UW.AI.Role.Beggar
UW.AI.Role.Thief
UW.AI.Role.Priest
UW.AI.Role.Scholar
UW.AI.Role.Soldier
UW.AI.Role.Commander
UW.AI.Role.Scout
UW.AI.Role.Bard
UW.AI.Role.Hunter
UW.AI.Role.Fisher
UW.AI.Role.Miner
UW.AI.Role.Alchemist
UW.AI.Role.Cook
UW.AI.Role.Tailor
UW.AI.Role.Courier
UW.AI.Role.Child
UW.AI.Role.Elder
UW.AI.Role.Boss
UW.AI.Role.Miniboss
UW.AI.Role.Companion
UW.AI.Role.Follower
```

### AI.AlertState — NPC Alert/Awareness Level

```
UW.AI.AlertState.Unaware
UW.AI.AlertState.Relaxed
UW.AI.AlertState.Suspicious
UW.AI.AlertState.Alert
UW.AI.AlertState.Combat
UW.AI.AlertState.Searching
UW.AI.AlertState.Fleeing
UW.AI.AlertState.Panicked
```

### AI.Personality — NPC Personality Traits (for LLM context)

```
UW.AI.Personality.Brave
UW.AI.Personality.Cowardly
UW.AI.Personality.Aggressive
UW.AI.Personality.Cautious
UW.AI.Personality.Greedy
UW.AI.Personality.Generous
UW.AI.Personality.Loyal
UW.AI.Personality.Selfish
UW.AI.Personality.Patient
UW.AI.Personality.Impulsive
UW.AI.Personality.Intelligent
UW.AI.Personality.Foolish
UW.AI.Personality.Honest
UW.AI.Personality.Deceptive
UW.AI.Personality.Compassionate
UW.AI.Personality.Cruel
UW.AI.Personality.Curious
UW.AI.Personality.Stubborn
UW.AI.Personality.Humorous
UW.AI.Personality.Serious
```

### AI.Perception — What the NPC Senses

```
UW.AI.Perception.Sight.Player
UW.AI.Perception.Sight.Enemy
UW.AI.Perception.Sight.Ally
UW.AI.Perception.Sight.Object
UW.AI.Perception.Sight.Projectile
UW.AI.Perception.Hearing.Footsteps
UW.AI.Perception.Hearing.Gunshot
UW.AI.Perception.Hearing.Explosion
UW.AI.Perception.Hearing.Voice
UW.AI.Perception.Hearing.Alarm
UW.AI.Perception.Hearing.Ambient
UW.AI.Perception.Touch.Damage
UW.AI.Perception.Touch.Proximity
UW.AI.Perception.Smell.Food
UW.AI.Perception.Smell.Fire
UW.AI.Perception.Smell.Blood
```

### AI.Memory — Memory Event Types

```
UW.AI.Memory.Episode.Combat
UW.AI.Memory.Episode.Social
UW.AI.Memory.Episode.Discovery
UW.AI.Memory.Episode.Trade
UW.AI.Memory.Episode.Death
UW.AI.Memory.Episode.Injury
UW.AI.Memory.Episode.Help
UW.AI.Memory.Episode.Betrayal
UW.AI.Memory.Outcome.Success
UW.AI.Memory.Outcome.Failure
UW.AI.Memory.Outcome.Neutral
UW.AI.Memory.Outcome.Fled
UW.AI.Memory.Outcome.Survived
```

### AI.Behavior — Current Behavior Classification

```
UW.AI.Behavior.Idle
UW.AI.Behavior.Patrol
UW.AI.Behavior.Guard
UW.AI.Behavior.Chase
UW.AI.Behavior.Flee
UW.AI.Behavior.Attack
UW.AI.Behavior.Defend
UW.AI.Behavior.Search
UW.AI.Behavior.Investigate
UW.AI.Behavior.Hide
UW.AI.Behavior.Loot
UW.AI.Behavior.Trade
UW.AI.Behavior.Craft
UW.AI.Behavior.Farm
UW.AI.Behavior.Fish
UW.AI.Behavior.Mine
UW.AI.Behavior.Cook
UW.AI.Behavior.Sleep
UW.AI.Behavior.Eat
UW.AI.Behavior.Drink
UW.AI.Behavior.Pray
UW.AI.Behavior.Converse
UW.AI.Behavior.Wander
UW.AI.Behavior.Follow
UW.AI.Behavior.Escort
UW.AI.Behavior.Retreat
UW.AI.Behavior.Rally
UW.AI.Behavior.Ambush
UW.AI.Behavior.Heal
UW.AI.Behavior.Repair
UW.AI.Behavior.Build
```

---

## 6. UWAbilityTags.h — Abilities, Effects & Attributes

**Path:** `Public/Abilities/UWAbilityTags.h`
**NEW file. GAS-related classification tags.**

### Ability — Ability Type Classification

```
UW.Ability.Melee.Light
UW.Ability.Melee.Heavy
UW.Ability.Melee.Combo
UW.Ability.Melee.Charge
UW.Ability.Melee.Spin
UW.Ability.Melee.Thrust
UW.Ability.Melee.Cleave
UW.Ability.Ranged.Shot
UW.Ability.Ranged.Burst
UW.Ability.Ranged.Charge
UW.Ability.Ranged.Spread
UW.Ability.Ranged.Beam
UW.Ability.Ranged.Lob
UW.Ability.Throw
UW.Ability.Block
UW.Ability.Parry
UW.Ability.Dodge
UW.Ability.Dash
UW.Ability.Jump
UW.Ability.DoubleJump
UW.Ability.WallJump
UW.Ability.Interact
UW.Ability.UseItem
UW.Ability.Heal.Self
UW.Ability.Heal.Target
UW.Ability.Heal.Area
UW.Ability.Buff.Self
UW.Ability.Buff.Target
UW.Ability.Buff.Area
UW.Ability.Debuff.Target
UW.Ability.Debuff.Area
UW.Ability.Summon
UW.Ability.Teleport
UW.Ability.Stealth
UW.Ability.Taunt
UW.Ability.Ultimate
UW.Ability.Passive
```

### Effect — GameplayEffect Type Tags

```
UW.Effect.Damage.Instant
UW.Effect.Damage.OverTime
UW.Effect.Heal.Instant
UW.Effect.Heal.OverTime
UW.Effect.Buff.Speed
UW.Effect.Buff.Damage
UW.Effect.Buff.Defense
UW.Effect.Buff.CritChance
UW.Effect.Buff.AttackSpeed
UW.Effect.Buff.Regen
UW.Effect.Buff.Resistance
UW.Effect.Buff.Lifesteal
UW.Effect.Debuff.Slow
UW.Effect.Debuff.Weaken
UW.Effect.Debuff.Vulnerable
UW.Effect.Debuff.Blind
UW.Effect.Debuff.Silence
UW.Effect.Debuff.Root
UW.Effect.Debuff.Stun
UW.Effect.Debuff.Fear
UW.Effect.Debuff.Charm
UW.Effect.Debuff.Taunt
UW.Effect.Debuff.Sleep
UW.Effect.Debuff.Confuse
UW.Effect.Debuff.Curse
UW.Effect.Debuff.Poison
UW.Effect.Debuff.Bleed
UW.Effect.Debuff.Burn
UW.Effect.Debuff.Freeze
UW.Effect.Debuff.Shock
UW.Effect.Shield
UW.Effect.Immunity
UW.Effect.Cleanse
UW.Effect.Resurrect
UW.Effect.Stealth
UW.Effect.Reveal
```

### Attribute — Attribute Identifiers

```
UW.Attribute.Health
UW.Attribute.MaxHealth
UW.Attribute.Shield
UW.Attribute.MaxShield
UW.Attribute.Stamina
UW.Attribute.MaxStamina
UW.Attribute.Mana
UW.Attribute.MaxMana
UW.Attribute.BaseDamage
UW.Attribute.AttackSpeed
UW.Attribute.CritChance
UW.Attribute.CritMultiplier
UW.Attribute.Armor
UW.Attribute.DamageReduction
UW.Attribute.BlockEfficiency
UW.Attribute.MoveSpeed
UW.Attribute.JumpHeight
UW.Attribute.SprintMultiplier
UW.Attribute.StaminaRegen
UW.Attribute.ManaRegen
UW.Attribute.HealthRegen
UW.Attribute.Level
UW.Attribute.Experience
UW.Attribute.Hunger
UW.Attribute.Thirst
UW.Attribute.Temperature
UW.Attribute.Sanity
UW.Attribute.Strength
UW.Attribute.Dexterity
UW.Attribute.Intelligence
UW.Attribute.Charisma
UW.Attribute.Luck
UW.Attribute.Perception
UW.Attribute.Endurance
```

### Cooldown — Ability Cooldown Groups

```
UW.Cooldown.Global
UW.Cooldown.Melee
UW.Cooldown.Ranged
UW.Cooldown.Ability
UW.Cooldown.Ultimate
UW.Cooldown.Item
UW.Cooldown.Dodge
UW.Cooldown.Heal
```

---

## 7. UWEnvironmentTags.h — World State

**Path:** `Public/Environment/UWEnvironmentTags.h`
**NEW file. Weather, time, biome, season.**

### Environment.Weather — Weather Conditions

```
UW.Environment.Weather.Clear
UW.Environment.Weather.Cloudy
UW.Environment.Weather.Overcast
UW.Environment.Weather.Rain.Light
UW.Environment.Weather.Rain.Heavy
UW.Environment.Weather.Storm.Thunder
UW.Environment.Weather.Storm.Hurricane
UW.Environment.Weather.Snow.Light
UW.Environment.Weather.Snow.Blizzard
UW.Environment.Weather.Fog
UW.Environment.Weather.Hail
UW.Environment.Weather.Sandstorm
UW.Environment.Weather.AcidRain
UW.Environment.Weather.MagicStorm
UW.Environment.Weather.AshFall
UW.Environment.Weather.Wind.Calm
UW.Environment.Weather.Wind.Breezy
UW.Environment.Weather.Wind.Gale
```

### Environment.TimeOfDay — Time Periods

```
UW.Environment.TimeOfDay.Dawn
UW.Environment.TimeOfDay.Morning
UW.Environment.TimeOfDay.Midday
UW.Environment.TimeOfDay.Afternoon
UW.Environment.TimeOfDay.Dusk
UW.Environment.TimeOfDay.Evening
UW.Environment.TimeOfDay.Night
UW.Environment.TimeOfDay.Midnight
```

### Environment.Season — Seasons

```
UW.Environment.Season.Spring
UW.Environment.Season.Summer
UW.Environment.Season.Autumn
UW.Environment.Season.Winter
UW.Environment.Season.Wet
UW.Environment.Season.Dry
```

### Environment.Biome — Biome/Region Types

```
UW.Environment.Biome.Forest
UW.Environment.Biome.Desert
UW.Environment.Biome.Tundra
UW.Environment.Biome.Swamp
UW.Environment.Biome.Mountain
UW.Environment.Biome.Plains
UW.Environment.Biome.Jungle
UW.Environment.Biome.Savanna
UW.Environment.Biome.Ocean
UW.Environment.Biome.Coast
UW.Environment.Biome.Underground
UW.Environment.Biome.Cave
UW.Environment.Biome.Volcanic
UW.Environment.Biome.Arctic
UW.Environment.Biome.Urban
UW.Environment.Biome.Ruins
UW.Environment.Biome.Dungeon
UW.Environment.Biome.Void
UW.Environment.Biome.Skylands
```

### Environment.Condition — Area-Level Conditions

```
UW.Environment.Condition.SafeZone
UW.Environment.Condition.DangerZone
UW.Environment.Condition.PvPEnabled
UW.Environment.Condition.NoBuild
UW.Environment.Condition.NoFly
UW.Environment.Condition.Underwater
UW.Environment.Condition.LowGravity
UW.Environment.Condition.HighGravity
UW.Environment.Condition.Toxic
UW.Environment.Condition.Irradiated
UW.Environment.Condition.Dark
UW.Environment.Condition.Bright
UW.Environment.Condition.Windy
UW.Environment.Condition.Slippery
UW.Environment.Condition.Muddy
UW.Environment.Condition.Flooded
```

### Environment.Light — Lighting Conditions

```
UW.Environment.Light.Bright
UW.Environment.Light.Dim
UW.Environment.Light.Dark
UW.Environment.Light.Pitch
UW.Environment.Light.Flickering
UW.Environment.Light.Colored
```

---

## 8. UWInteractionTags.h — Interaction Types

**Path:** `Public/Interaction/UWInteractionTags.h`
**NEW file.**

### Interaction.Type — What Kind of Interaction

```
UW.Interaction.Type.Use
UW.Interaction.Type.Pickup
UW.Interaction.Type.Drop
UW.Interaction.Type.Equip
UW.Interaction.Type.Unequip
UW.Interaction.Type.Open
UW.Interaction.Type.Close
UW.Interaction.Type.Lock
UW.Interaction.Type.Unlock
UW.Interaction.Type.Read
UW.Interaction.Type.Examine
UW.Interaction.Type.Talk
UW.Interaction.Type.Trade
UW.Interaction.Type.Sit
UW.Interaction.Type.Sleep
UW.Interaction.Type.Cook
UW.Interaction.Type.Craft
UW.Interaction.Type.Repair
UW.Interaction.Type.Build
UW.Interaction.Type.Demolish
UW.Interaction.Type.Mine
UW.Interaction.Type.Chop
UW.Interaction.Type.Fish
UW.Interaction.Type.Harvest
UW.Interaction.Type.Plant
UW.Interaction.Type.Water
UW.Interaction.Type.Feed
UW.Interaction.Type.Pet
UW.Interaction.Type.Mount
UW.Interaction.Type.Dismount
UW.Interaction.Type.Push
UW.Interaction.Type.Pull
UW.Interaction.Type.Rotate
UW.Interaction.Type.Throw
UW.Interaction.Type.Activate
UW.Interaction.Type.Deactivate
UW.Interaction.Type.Steal
UW.Interaction.Type.Loot
UW.Interaction.Type.Pray
UW.Interaction.Type.Play
UW.Interaction.Type.Tune
UW.Interaction.Type.Fill
UW.Interaction.Type.Empty
```

### Interaction.Requirement — Prerequisites for Interaction

```
UW.Interaction.Requirement.Key
UW.Interaction.Requirement.Tool
UW.Interaction.Requirement.Skill
UW.Interaction.Requirement.Level
UW.Interaction.Requirement.Quest
UW.Interaction.Requirement.Reputation
UW.Interaction.Requirement.Item
UW.Interaction.Requirement.EmptyHands
UW.Interaction.Requirement.Crouch
UW.Interaction.Requirement.Proximity
UW.Interaction.Requirement.LineOfSight
UW.Interaction.Requirement.NoEnemies
UW.Interaction.Requirement.DayOnly
UW.Interaction.Requirement.NightOnly
```

---

## 9. UWPresetTags.h — Object Preset Identifiers

**Path:** `Public/Taxonomy/UWPresetTags.h`
**NEW file. Preset DataAsset identifiers — NOT the property bundles themselves, just the tag names.**

### Preset — Object Archetypes

```
UW.Preset.Furniture.Chair
UW.Preset.Furniture.Table
UW.Preset.Furniture.Bed
UW.Preset.Furniture.Shelf
UW.Preset.Furniture.Cabinet
UW.Preset.Furniture.Chest
UW.Preset.Furniture.Bench
UW.Preset.Furniture.Desk
UW.Preset.Furniture.Throne
UW.Preset.Furniture.Wardrobe
UW.Preset.Furniture.Door
UW.Preset.Furniture.Bookshelf
UW.Preset.Furniture.Altar
UW.Preset.Furniture.Vase

UW.Preset.Weapon.Sword
UW.Preset.Weapon.Axe
UW.Preset.Weapon.Mace
UW.Preset.Weapon.Bow
UW.Preset.Weapon.Crossbow
UW.Preset.Weapon.Dagger
UW.Preset.Weapon.Staff
UW.Preset.Weapon.Spear
UW.Preset.Weapon.Shield
UW.Preset.Weapon.Pistol
UW.Preset.Weapon.Rifle
UW.Preset.Weapon.Shotgun
UW.Preset.Weapon.Grenade

UW.Preset.Food.Apple
UW.Preset.Food.Bread
UW.Preset.Food.Meat
UW.Preset.Food.Potion
UW.Preset.Food.Water
UW.Preset.Food.Ale

UW.Preset.Container.Barrel
UW.Preset.Container.Crate
UW.Preset.Container.Sack
UW.Preset.Container.Urn
UW.Preset.Container.TreasureChest

UW.Preset.Nature.Tree
UW.Preset.Nature.Rock
UW.Preset.Nature.Bush
UW.Preset.Nature.Flower

UW.Preset.Light.Torch
UW.Preset.Light.Lantern
UW.Preset.Light.Campfire
UW.Preset.Light.Chandelier
UW.Preset.Light.Candle

UW.Preset.Trap.Spike
UW.Preset.Trap.Tripwire
UW.Preset.Trap.PitFall
UW.Preset.Trap.PressurePlate

UW.Preset.Vehicle.Cart
UW.Preset.Vehicle.Boat
UW.Preset.Vehicle.Horse

UW.Preset.Misc.Book
UW.Preset.Misc.Key
UW.Preset.Misc.Scroll
UW.Preset.Misc.Coin
UW.Preset.Misc.Gem
UW.Preset.Misc.Map
UW.Preset.Misc.Compass
UW.Preset.Misc.Rope
UW.Preset.Misc.Instrument
```

---

## 10. UWModuleTags.h — Gameplay Modules & Genre Templates

**Path:** `Public/Core/UWModuleTags.h`
**NEW file.**

### Module — Gameplay Module Identifiers

```
UW.Module.Combat
UW.Module.Inventory
UW.Module.Equipment
UW.Module.Scoring
UW.Module.Health
UW.Module.Stamina
UW.Module.Quest
UW.Module.Dialog
UW.Module.Economy
UW.Module.Crafting
UW.Module.Building
UW.Module.Farming
UW.Module.Fishing
UW.Module.Mining
UW.Module.Cooking
UW.Module.Survival
UW.Module.Stealth
UW.Module.Vehicle
UW.Module.Pet
UW.Module.Mount
UW.Module.Housing
UW.Module.Weather
UW.Module.DayNight
UW.Module.Reputation
UW.Module.Faction
UW.Module.Racing
UW.Module.Puzzle
UW.Module.Photography
UW.Module.Music
UW.Module.Parkour
UW.Module.Swimming
UW.Module.Physics
UW.Module.Ecology
UW.Module.Power
UW.Module.Construction
UW.Module.ProcGen
UW.Module.Logic
UW.Module.Social
UW.Module.Information
```

### Genre — Genre Template Identifiers

```
UW.Genre.Shooter.Arena
UW.Genre.Shooter.BattleRoyale
UW.Genre.Shooter.Tactical
UW.Genre.RPG.Action
UW.Genre.RPG.Dungeon
UW.Genre.RPG.OpenWorld
UW.Genre.Survival.Wilderness
UW.Genre.Survival.Zombie
UW.Genre.Survival.Space
UW.Genre.Sandbox.Creative
UW.Genre.Sandbox.Building
UW.Genre.Racing.Arcade
UW.Genre.Racing.Simulation
UW.Genre.Horror.Survival
UW.Genre.Horror.Psychological
UW.Genre.Platformer.2D
UW.Genre.Platformer.3D
UW.Genre.Strategy.RTS
UW.Genre.Strategy.TowerDefense
UW.Genre.Social.Hub
UW.Genre.Social.Party
UW.Genre.Adventure.Puzzle
UW.Genre.Adventure.Exploration
UW.Genre.Sports.Ball
UW.Genre.Sports.Combat
UW.Genre.Stealth.Infiltration
UW.Genre.Farming.Sim
```

---

## 11. UWQuestTags.h — Quest & Progression System

**Path:** `Public/Quest/UWQuestTags.h`
**NEW file.**

### Quest.Type — Quest Classification

```
UW.Quest.Type.Main
UW.Quest.Type.Side
UW.Quest.Type.Daily
UW.Quest.Type.Weekly
UW.Quest.Type.Event
UW.Quest.Type.Hidden
UW.Quest.Type.Repeatable
UW.Quest.Type.Tutorial
UW.Quest.Type.Bounty
UW.Quest.Type.Escort
UW.Quest.Type.Delivery
UW.Quest.Type.Collection
UW.Quest.Type.Kill
UW.Quest.Type.Exploration
UW.Quest.Type.Puzzle
UW.Quest.Type.Defense
UW.Quest.Type.Rescue
UW.Quest.Type.Crafting
UW.Quest.Type.Faction
```

### Quest.Objective — Objective Types

```
UW.Quest.Objective.Kill
UW.Quest.Objective.Collect
UW.Quest.Objective.Deliver
UW.Quest.Objective.Reach
UW.Quest.Objective.Escort
UW.Quest.Objective.Defend
UW.Quest.Objective.Survive
UW.Quest.Objective.Craft
UW.Quest.Objective.Talk
UW.Quest.Objective.Investigate
UW.Quest.Objective.Find
UW.Quest.Objective.Use
UW.Quest.Objective.Build
UW.Quest.Objective.Destroy
UW.Quest.Objective.Capture
UW.Quest.Objective.Stealth
UW.Quest.Objective.Race
UW.Quest.Objective.Solve
UW.Quest.Objective.Trade
UW.Quest.Objective.Photo
```

### Quest.Status — Quest State

```
UW.Quest.Status.Undiscovered
UW.Quest.Status.Available
UW.Quest.Status.Active
UW.Quest.Status.Complete
UW.Quest.Status.Failed
UW.Quest.Status.Abandoned
UW.Quest.Status.Locked
UW.Quest.Status.Expired
```

### Quest.Reward — Reward Types

```
UW.Quest.Reward.XP
UW.Quest.Reward.Gold
UW.Quest.Reward.Item
UW.Quest.Reward.Equipment
UW.Quest.Reward.Recipe
UW.Quest.Reward.Skill
UW.Quest.Reward.Reputation
UW.Quest.Reward.Title
UW.Quest.Reward.Cosmetic
UW.Quest.Reward.Unlock
```

### Achievement — Achievement Categories

```
UW.Achievement.Combat
UW.Achievement.Exploration
UW.Achievement.Social
UW.Achievement.Crafting
UW.Achievement.Collection
UW.Achievement.Story
UW.Achievement.Challenge
UW.Achievement.Hidden
UW.Achievement.Seasonal
```

---

## 12. UWNavigationTags.h — Spatial & Navigation

**Path:** `Public/Navigation/UWNavigationTags.h`
**NEW file.**

### Zone — Zone/Area Classification

```
UW.Zone.Spawn
UW.Zone.SafeZone
UW.Zone.CombatZone
UW.Zone.PvPZone
UW.Zone.BossArena
UW.Zone.Dungeon
UW.Zone.Town
UW.Zone.Wilderness
UW.Zone.Underground
UW.Zone.Interior
UW.Zone.Exterior
UW.Zone.ControlPoint
UW.Zone.ControlPoint.A
UW.Zone.ControlPoint.B
UW.Zone.ControlPoint.C
UW.Zone.CaptureZone
UW.Zone.RestrictedArea
UW.Zone.DeathZone
UW.Zone.TriggerZone
UW.Zone.Checkpoint
UW.Zone.Shop
UW.Zone.Crafting
UW.Zone.Housing
```

### Nav — Navigation Hints (for AI pathfinding)

```
UW.Nav.Point.Patrol
UW.Nav.Point.Guard
UW.Nav.Point.Sniper
UW.Nav.Point.Cover
UW.Nav.Point.Flank
UW.Nav.Point.Retreat
UW.Nav.Point.Ambush
UW.Nav.Point.Rally
UW.Nav.Point.Gather
UW.Nav.Point.Rest
UW.Nav.Point.LookOut
UW.Nav.Point.Entry
UW.Nav.Point.Exit
UW.Nav.Point.ChokePoint
UW.Nav.Point.HighGround
UW.Nav.Point.Shortcut
```

### Nav.Link — Navigation Link Types

```
UW.Nav.Link.Jump
UW.Nav.Link.Climb
UW.Nav.Link.Swim
UW.Nav.Link.Crawl
UW.Nav.Link.Vault
UW.Nav.Link.Zipline
UW.Nav.Link.Ladder
UW.Nav.Link.Teleporter
UW.Nav.Link.Door
UW.Nav.Link.DestructibleWall
```

### Landmark — Points of Interest

```
UW.Landmark.Building
UW.Landmark.Monument
UW.Landmark.Bridge
UW.Landmark.Tower
UW.Landmark.Gate
UW.Landmark.Fountain
UW.Landmark.Market
UW.Landmark.Temple
UW.Landmark.Mine
UW.Landmark.Camp
UW.Landmark.Ruin
UW.Landmark.Dock
UW.Landmark.Farm
UW.Landmark.Cave
```

---

## 13. UWActionTags.h — NPC/Player Action Classification

**Path:** `Public/AI/UWActionTags.h`
**NEW file. Tags used by Tier 2 (Tactical) action scoring.**

### Action.Combat — Combat Actions

```
UW.Action.Combat.Attack
UW.Action.Combat.Attack.Melee
UW.Action.Combat.Attack.Ranged
UW.Action.Combat.Attack.Area
UW.Action.Combat.Defend
UW.Action.Combat.Block
UW.Action.Combat.Dodge
UW.Action.Combat.Parry
UW.Action.Combat.Flank
UW.Action.Combat.Suppress
UW.Action.Combat.Retreat
UW.Action.Combat.Advance
UW.Action.Combat.TakeCover
UW.Action.Combat.ThrowGrenade
UW.Action.Combat.SetTrap
UW.Action.Combat.Reload
UW.Action.Combat.SwapWeapon
UW.Action.Combat.UseAbility
UW.Action.Combat.HealSelf
UW.Action.Combat.HealAlly
UW.Action.Combat.Revive
UW.Action.Combat.CallReinforcements
UW.Action.Combat.Ambush
UW.Action.Combat.Charge
UW.Action.Combat.Snipe
UW.Action.Combat.Execute
```

### Action.Social — Social Actions

```
UW.Action.Social.Greet
UW.Action.Social.Talk
UW.Action.Social.Trade
UW.Action.Social.Gift
UW.Action.Social.Barter
UW.Action.Social.Compliment
UW.Action.Social.Insult
UW.Action.Social.Threaten
UW.Action.Social.Persuade
UW.Action.Social.Deceive
UW.Action.Social.Beg
UW.Action.Social.Dismiss
UW.Action.Social.Follow
UW.Action.Social.Lead
UW.Action.Social.Emote
UW.Action.Social.Wave
UW.Action.Social.Bow
UW.Action.Social.Dance
UW.Action.Social.Laugh
UW.Action.Social.Cry
```

### Action.Movement — Movement Actions

```
UW.Action.Movement.MoveTo
UW.Action.Movement.Patrol
UW.Action.Movement.Flee
UW.Action.Movement.Follow
UW.Action.Movement.Wander
UW.Action.Movement.Sprint
UW.Action.Movement.Sneak
UW.Action.Movement.Climb
UW.Action.Movement.Swim
UW.Action.Movement.Jump
UW.Action.Movement.Teleport
UW.Action.Movement.Mount
UW.Action.Movement.Dismount
UW.Action.Movement.PathfindTo
UW.Action.Movement.StopMoving
```

### Action.Interaction — World Interaction Actions

```
UW.Action.Interaction.PickUp
UW.Action.Interaction.Drop
UW.Action.Interaction.Use
UW.Action.Interaction.Open
UW.Action.Interaction.Close
UW.Action.Interaction.Activate
UW.Action.Interaction.Examine
UW.Action.Interaction.Loot
UW.Action.Interaction.Craft
UW.Action.Interaction.Cook
UW.Action.Interaction.Build
UW.Action.Interaction.Repair
UW.Action.Interaction.Harvest
UW.Action.Interaction.Mine
UW.Action.Interaction.Fish
```

### Action.Self — Self-Directed Actions

```
UW.Action.Self.Wait
UW.Action.Self.Rest
UW.Action.Self.Eat
UW.Action.Self.Drink
UW.Action.Self.Sleep
UW.Action.Self.Meditate
UW.Action.Self.Pray
UW.Action.Self.Think
UW.Action.Self.EquipItem
UW.Action.Self.UseItem
UW.Action.Self.ReadBook
UW.Action.Self.PlayInstrument
```

---

## 14. UWStrategyTags.h — Strategic Layer Tags

**Path:** `Public/AI/UWStrategyTags.h`
**NEW file. Tags used by Tier 3 (Strategic) for goals and strategy.**

### Strategy — High-Level Strategy Types

```
UW.Strategy.Aggressive
UW.Strategy.Defensive
UW.Strategy.Evasive
UW.Strategy.Stealthy
UW.Strategy.Supportive
UW.Strategy.Balanced
UW.Strategy.Berserker
UW.Strategy.Sniper
UW.Strategy.Flanker
UW.Strategy.Tank
UW.Strategy.HitAndRun
UW.Strategy.Siege
UW.Strategy.Guerrilla
UW.Strategy.Diplomatic
UW.Strategy.Economic
UW.Strategy.Explorative
```

### Goal — NPC Goal Types

```
UW.Goal.Combat.EliminateTarget
UW.Goal.Combat.DefendPosition
UW.Goal.Combat.CaptureZone
UW.Goal.Combat.Survive
UW.Goal.Combat.EscortAlly
UW.Goal.Combat.RetrieveItem
UW.Goal.Combat.HoldLine
UW.Goal.Combat.Ambush
UW.Goal.Combat.Patrol

UW.Goal.Social.BuildRelationship
UW.Goal.Social.Trade
UW.Goal.Social.DeliverMessage
UW.Goal.Social.GatherInformation
UW.Goal.Social.Entertain
UW.Goal.Social.Recruit

UW.Goal.Exploration.ExploreArea
UW.Goal.Exploration.FindObject
UW.Goal.Exploration.MapTerritory
UW.Goal.Exploration.DiscoverSecret
UW.Goal.Exploration.ScoutAhead

UW.Goal.Survival.FindFood
UW.Goal.Survival.FindShelter
UW.Goal.Survival.FindWater
UW.Goal.Survival.StayWarm
UW.Goal.Survival.AvoidDanger

UW.Goal.Economy.EarnMoney
UW.Goal.Economy.CollectResources
UW.Goal.Economy.FulfillOrder
UW.Goal.Economy.RestockInventory

UW.Goal.Personal.ReturnHome
UW.Goal.Personal.Rest
UW.Goal.Personal.Practice
UW.Goal.Personal.Worship
UW.Goal.Personal.Mourn

UW.Goal.Testing.CoverArea
UW.Goal.Testing.TestFeature
UW.Goal.Testing.StressTest
UW.Goal.Testing.FindBugs
UW.Goal.Testing.MeasureBalance
```

---

## 15. UWFactionTags.h — Factions & Reputation

**Path:** `Public/Social/UWFactionTags.h`
**NEW file.**

### Faction — Faction Identifiers (extensible by creators)

```
UW.Faction.Player
UW.Faction.Neutral
UW.Faction.Hostile
UW.Faction.Wildlife
UW.Faction.Merchant
UW.Faction.Guard
UW.Faction.Bandit
UW.Faction.Undead
UW.Faction.Demon
UW.Faction.Guild.Warrior
UW.Faction.Guild.Mage
UW.Faction.Guild.Thief
UW.Faction.Kingdom.Castle
UW.Faction.Kingdom.Village
UW.Faction.Custom1
UW.Faction.Custom2
UW.Faction.Custom3
```

### Reputation — Reputation Level Tags

```
UW.Reputation.Hated
UW.Reputation.Hostile
UW.Reputation.Unfriendly
UW.Reputation.Neutral
UW.Reputation.Friendly
UW.Reputation.Honored
UW.Reputation.Revered
UW.Reputation.Exalted
```

### Social.Relationship — NPC-to-NPC/Player Relationships

```
UW.Social.Relationship.Stranger
UW.Social.Relationship.Acquaintance
UW.Social.Relationship.Friend
UW.Social.Relationship.CloseFriend
UW.Social.Relationship.Rival
UW.Social.Relationship.Enemy
UW.Social.Relationship.Lover
UW.Social.Relationship.Spouse
UW.Social.Relationship.Family
UW.Social.Relationship.Master
UW.Social.Relationship.Servant
UW.Social.Relationship.Mentor
UW.Social.Relationship.Student
UW.Social.Relationship.Ally
UW.Social.Relationship.Vassal
UW.Social.Relationship.Overlord
```

### Social.Ownership — Object Ownership Tags

```
UW.Social.Ownership.Owned
UW.Social.Ownership.Unowned
UW.Social.Ownership.Shared
UW.Social.Ownership.Stolen
UW.Social.Ownership.Quest
UW.Social.Ownership.Public
UW.Social.Ownership.Contraband
```

---

## 16. UWAffordanceTags.h — Agent-Object Affordances (SOMA-Inspired)

**Path:** `Public/Taxonomy/UWAffordanceTags.h`
**NEW file. What agents CAN DO with objects. Critical for AI reasoning chain: Need → Affordance → Object.**

> **Design rationale:** Inspired by the SOMA robotics ontology and Gibson's affordance theory. Property tags describe intrinsic qualities (breakable, heavy). Affordance tags describe the relationship between an agent and an object — what actions the agent can perform. An NPC's Tier 2 (Tactical) queries: "which objects here satisfy my current need?" → finds objects by Affordance tags.

### Affordance.Grasp — Physical Manipulation

```
UW.Affordance.Grasp.Pickup
UW.Affordance.Grasp.Carry
UW.Affordance.Grasp.Throw
UW.Affordance.Grasp.Wield
UW.Affordance.Grasp.Push
UW.Affordance.Grasp.Pull
UW.Affordance.Grasp.Rotate
UW.Affordance.Grasp.Stack
UW.Affordance.Grasp.Attach
UW.Affordance.Grasp.Detach
```

### Affordance.Traverse — Movement Through/On/Over

```
UW.Affordance.Traverse.WalkOn
UW.Affordance.Traverse.SitOn
UW.Affordance.Traverse.LieOn
UW.Affordance.Traverse.ClimbOn
UW.Affordance.Traverse.HangFrom
UW.Affordance.Traverse.SwingFrom
UW.Affordance.Traverse.SlideDown
UW.Affordance.Traverse.JumpOver
UW.Affordance.Traverse.CrawlUnder
UW.Affordance.Traverse.PassThrough
UW.Affordance.Traverse.SwimIn
UW.Affordance.Traverse.DiveInto
UW.Affordance.Traverse.TeleportVia
```

### Affordance.Contain — Container Operations

```
UW.Affordance.Contain.PutInto
UW.Affordance.Contain.TakeFrom
UW.Affordance.Contain.Fill
UW.Affordance.Contain.Empty
UW.Affordance.Contain.Store
```

### Affordance.Transform — Changing Object State

```
UW.Affordance.Transform.Cut
UW.Affordance.Transform.Break
UW.Affordance.Transform.Crush
UW.Affordance.Transform.Melt
UW.Affordance.Transform.Freeze
UW.Affordance.Transform.Burn
UW.Affordance.Transform.Cook
UW.Affordance.Transform.Brew
UW.Affordance.Transform.Forge
UW.Affordance.Transform.Carve
UW.Affordance.Transform.Weave
UW.Affordance.Transform.Mix
UW.Affordance.Transform.Combine
UW.Affordance.Transform.Refine
UW.Affordance.Transform.Disassemble
UW.Affordance.Transform.Repair
UW.Affordance.Transform.Upgrade
UW.Affordance.Transform.Enchant
```

### Affordance.Consume — Using Up

```
UW.Affordance.Consume.Eat
UW.Affordance.Consume.Drink
UW.Affordance.Consume.Inhale
UW.Affordance.Consume.Read
UW.Affordance.Consume.Fuel
UW.Affordance.Consume.Absorb
```

### Affordance.Activate — Triggering Mechanisms

```
UW.Affordance.Activate.Toggle
UW.Affordance.Activate.Press
UW.Affordance.Activate.Pull
UW.Affordance.Activate.Turn
UW.Affordance.Activate.Insert
UW.Affordance.Activate.Unlock
UW.Affordance.Activate.Ignite
UW.Affordance.Activate.Extinguish
UW.Affordance.Activate.Aim
UW.Affordance.Activate.Fire
UW.Affordance.Activate.Reload
UW.Affordance.Activate.Charge
```

### Affordance.Provide — What Object Passively Provides

```
UW.Affordance.Provide.Light
UW.Affordance.Provide.Heat
UW.Affordance.Provide.Shelter
UW.Affordance.Provide.Cover
UW.Affordance.Provide.Concealment
UW.Affordance.Provide.Shade
UW.Affordance.Provide.Power
UW.Affordance.Provide.Sound
UW.Affordance.Provide.Information
UW.Affordance.Provide.Healing
UW.Affordance.Provide.Oxygen
```

### Affordance.Satisfy — Which Agent Needs This Object Can Fulfill

```
UW.Affordance.Satisfy.Hunger
UW.Affordance.Satisfy.Thirst
UW.Affordance.Satisfy.Rest
UW.Affordance.Satisfy.Warmth
UW.Affordance.Satisfy.Safety
UW.Affordance.Satisfy.Social
UW.Affordance.Satisfy.Entertainment
UW.Affordance.Satisfy.Knowledge
UW.Affordance.Satisfy.Hygiene
UW.Affordance.Satisfy.Comfort
```

### Affordance.Social — Social Interactions With Object/NPC

```
UW.Affordance.Social.TalkTo
UW.Affordance.Social.TradeWith
UW.Affordance.Social.GiveGift
UW.Affordance.Social.Command
UW.Affordance.Social.Follow
UW.Affordance.Social.GatherAround
```

---

## 17. UWNeedTags.h — NPC Needs Hierarchy (Utility AI)

**Path:** `Public/AI/UWNeedTags.h`
**NEW file. Maslow-inspired needs for NPC utility AI scoring. The AI reasoning chain: Need (high) → search Affordance.Satisfy.* → find matching objects → score action.**

### Need.Physiological — Basic Survival Needs

```
UW.Need.Physiological.Hunger
UW.Need.Physiological.Thirst
UW.Need.Physiological.Sleep
UW.Need.Physiological.Warmth
UW.Need.Physiological.Coolness
UW.Need.Physiological.Oxygen
UW.Need.Physiological.Health
```

### Need.Safety — Security Needs

```
UW.Need.Safety.PhysicalSafety
UW.Need.Safety.Shelter
UW.Need.Safety.WeaponReady
UW.Need.Safety.ArmorReady
UW.Need.Safety.Escape
UW.Need.Safety.ResourceSecurity
```

### Need.Social — Belonging Needs

```
UW.Need.Social.Belonging
UW.Need.Social.Friendship
UW.Need.Social.Romance
UW.Need.Social.FamilyBond
UW.Need.Social.GroupIdentity
UW.Need.Social.Communication
```

### Need.Esteem — Status/Achievement Needs

```
UW.Need.Esteem.Respect
UW.Need.Esteem.Status
UW.Need.Esteem.Achievement
UW.Need.Esteem.Mastery
UW.Need.Esteem.Recognition
UW.Need.Esteem.Autonomy
```

### Need.Growth — Self-Actualization

```
UW.Need.Growth.Creativity
UW.Need.Growth.Exploration
UW.Need.Growth.Knowledge
UW.Need.Growth.Purpose
```

### Need.Drive — Immediate Behavioral Motivators

```
UW.Need.Drive.Curiosity
UW.Need.Drive.Greed
UW.Need.Drive.Revenge
UW.Need.Drive.Duty
UW.Need.Drive.Loyalty
UW.Need.Drive.SelfPreservation
UW.Need.Drive.Altruism
UW.Need.Drive.Ambition
```

---

## 18. UWAudioTags.h — Audio Classification

**Path:** `Public/Audio/UWAudioTags.h`
**NEW file. Surface types for footstep/impact sounds, reverb zones, sound categories.**

### Audio.Surface — Physical Surface for Footsteps/Impacts

```
UW.Audio.Surface.Concrete
UW.Audio.Surface.Wood
UW.Audio.Surface.Metal
UW.Audio.Surface.Gravel
UW.Audio.Surface.Sand
UW.Audio.Surface.Grass
UW.Audio.Surface.Mud
UW.Audio.Surface.Water
UW.Audio.Surface.Snow
UW.Audio.Surface.Ice
UW.Audio.Surface.Carpet
UW.Audio.Surface.Tile
UW.Audio.Surface.Glass
UW.Audio.Surface.Dirt
UW.Audio.Surface.Stone
UW.Audio.Surface.Flesh
```

### Audio.Reverb — Reverb Zone Classification

```
UW.Audio.Reverb.None
UW.Audio.Reverb.SmallRoom
UW.Audio.Reverb.LargeRoom
UW.Audio.Reverb.Hall
UW.Audio.Reverb.Cave
UW.Audio.Reverb.Canyon
UW.Audio.Reverb.Tunnel
UW.Audio.Reverb.Forest
UW.Audio.Reverb.OpenField
UW.Audio.Reverb.Underwater
UW.Audio.Reverb.Cathedral
```

### Audio.Category — Sound Mixing Categories

```
UW.Audio.Category.Ambient
UW.Audio.Category.Music
UW.Audio.Category.SFX
UW.Audio.Category.Voice
UW.Audio.Category.UI
UW.Audio.Category.Foley
UW.Audio.Category.Stinger
UW.Audio.Category.Cinematic
```

---

## 19. UWNetTags.h — Networking / Replication

**Path:** `Public/Net/UWNetTags.h`
**NEW file. Replication priority, relevancy, and authority hints.**

### Net.Priority — Replication Priority

```
UW.Net.Priority.Critical
UW.Net.Priority.High
UW.Net.Priority.Normal
UW.Net.Priority.Low
UW.Net.Priority.Background
```

### Net.Relevancy — Network Relevancy Rules

```
UW.Net.Relevancy.Always
UW.Net.Relevancy.OwnerOnly
UW.Net.Relevancy.TeamOnly
UW.Net.Relevancy.Proximity
UW.Net.Relevancy.LineOfSight
UW.Net.Relevancy.Never
```

### Net.Authority — Authority Model

```
UW.Net.Authority.Server
UW.Net.Authority.Client
UW.Net.Authority.Predicted
UW.Net.Authority.Simulated
```

### Net.Dormancy — Dormancy State

```
UW.Net.Dormancy.Awake
UW.Net.Dormancy.Dormant
UW.Net.Dormancy.Initial
```

---

## 20. UWAccessibilityTags.h — Accessibility Features (Microsoft/ESA Standard)

**Path:** `Public/Platform/UWAccessibilityTags.h`
**NEW file. Per-world metadata declaring which accessibility features are supported. Based on Microsoft Gaming Accessibility Feature Tags v2.0.1.**

### Accessibility.Audio

```
UW.Accessibility.Audio.MultipleVolumeControls
UW.Accessibility.Audio.MonoSound
UW.Accessibility.Audio.NarratedMenus
UW.Accessibility.Audio.AudioDescription
UW.Accessibility.Audio.VisualAudioRepresentation
```

### Accessibility.Visual

```
UW.Accessibility.Visual.Subtitles
UW.Accessibility.Visual.ScreenNarration
UW.Accessibility.Visual.HighContrast
UW.Accessibility.Visual.ColorblindMode
UW.Accessibility.Visual.ScreenMagnification
UW.Accessibility.Visual.MotionReduction
UW.Accessibility.Visual.FlashReduction
UW.Accessibility.Visual.LargeText
```

### Accessibility.Input

```
UW.Accessibility.Input.BasicRemapping
UW.Accessibility.Input.FullRemapping
UW.Accessibility.Input.StickInversion
UW.Accessibility.Input.NoButtonHolds
UW.Accessibility.Input.NoQTEs
UW.Accessibility.Input.OneHandedPlay
UW.Accessibility.Input.TouchAlternatives
UW.Accessibility.Input.AimAssist
```

### Accessibility.Gameplay

```
UW.Accessibility.Gameplay.DifficultyLevels
UW.Accessibility.Gameplay.SaveAnytime
UW.Accessibility.Gameplay.SkipChallenges
UW.Accessibility.Gameplay.InvincibilityMode
UW.Accessibility.Gameplay.SlowMotion
UW.Accessibility.Gameplay.NavigationAssist
```

---

## 21. UWContentRatingTags.h — Content Classification (ESRB/PEGI/IARC)

**Path:** `Public/Platform/UWContentRatingTags.h`
**NEW file. Required for UGC platform compliance. Auto-detectable from gameplay tag presence (e.g., Damage.* + Property.Visual.Gore → ContentRating.Violence.Realistic).**

### ContentRating.Violence

```
UW.ContentRating.Violence.None
UW.ContentRating.Violence.Cartoon
UW.ContentRating.Violence.Fantasy
UW.ContentRating.Violence.Realistic
UW.ContentRating.Violence.Intense
UW.ContentRating.Violence.Gore
```

### ContentRating.Language

```
UW.ContentRating.Language.None
UW.ContentRating.Language.Mild
UW.ContentRating.Language.Strong
UW.ContentRating.Language.CrudeHumor
```

### ContentRating.Sexual

```
UW.ContentRating.Sexual.None
UW.ContentRating.Sexual.Suggestive
UW.ContentRating.Sexual.PartialNudity
```

### ContentRating.Substances

```
UW.ContentRating.Substances.None
UW.ContentRating.Substances.Tobacco
UW.ContentRating.Substances.Alcohol
UW.ContentRating.Substances.Drugs
```

### ContentRating.Fear

```
UW.ContentRating.Fear.None
UW.ContentRating.Fear.Mild
UW.ContentRating.Fear.Intense
UW.ContentRating.Fear.Horror
```

### ContentRating.Interactive

```
UW.ContentRating.Interactive.UsersInteract
UW.ContentRating.Interactive.InGamePurchases
UW.ContentRating.Interactive.UserGeneratedContent
UW.ContentRating.Interactive.UnrestrictedInternet
```

---

## 22. UWGameModeTags.h — Game Mode Configuration

**Path:** `Public/Core/UWGameModeTags.h`
**NEW file.**

### GameMode.TeamStructure

```
UW.GameMode.TeamStructure.FFA
UW.GameMode.TeamStructure.Teams
UW.GameMode.TeamStructure.Coop
UW.GameMode.TeamStructure.Solo
UW.GameMode.TeamStructure.Asymmetric
```

### GameMode.WinCondition

```
UW.GameMode.WinCondition.Score
UW.GameMode.WinCondition.Elimination
UW.GameMode.WinCondition.Survival
UW.GameMode.WinCondition.Objective
UW.GameMode.WinCondition.Time
UW.GameMode.WinCondition.Race
UW.GameMode.WinCondition.Capture
UW.GameMode.WinCondition.Extraction
UW.GameMode.WinCondition.KingOfHill
UW.GameMode.WinCondition.Payload
UW.GameMode.WinCondition.BattleRoyale
UW.GameMode.WinCondition.Domination
UW.GameMode.WinCondition.CTF
```

### GameMode.Respawn

```
UW.GameMode.Respawn.None
UW.GameMode.Respawn.Instant
UW.GameMode.Respawn.Delayed
UW.GameMode.Respawn.Wave
UW.GameMode.Respawn.Revive
UW.GameMode.Respawn.Checkpoint
```

### GameMode.Progression

```
UW.GameMode.Progression.Linear
UW.GameMode.Progression.OpenWorld
UW.GameMode.Progression.Procedural
UW.GameMode.Progression.Roguelike
UW.GameMode.Progression.Sandbox
UW.GameMode.Progression.Narrative
```

---

## 23. UWUGCTags.h — User-Generated Content Metadata

**Path:** `Public/Platform/UWUGCTags.h`
**NEW file. Metadata for published worlds/content on the platform.**

### UGC.Status — Publication State

```
UW.UGC.Status.Draft
UW.UGC.Status.Review
UW.UGC.Status.Published
UW.UGC.Status.Featured
UW.UGC.Status.Deprecated
UW.UGC.Status.Banned
UW.UGC.Status.Archived
```

### UGC.ContentType — What Kind of Content

```
UW.UGC.ContentType.World
UW.UGC.ContentType.GameMode
UW.UGC.ContentType.Character
UW.UGC.ContentType.Item
UW.UGC.ContentType.Vehicle
UW.UGC.ContentType.Building
UW.UGC.ContentType.Map
UW.UGC.ContentType.Script
UW.UGC.ContentType.Sound
UW.UGC.ContentType.Music
```

### UGC.PlayerCount — Recommended Player Count

```
UW.UGC.PlayerCount.Solo
UW.UGC.PlayerCount.Duo
UW.UGC.PlayerCount.SmallGroup
UW.UGC.PlayerCount.LargeGroup
UW.UGC.PlayerCount.Massive
```

---

## 24. UWPhysicsTags.h — Physics Simulation Properties

**Path:** `Public/Physics/UWPhysicsTags.h`
**NEW file. Deep simulation-level physics properties for universal world simulator. These go beyond the behavioral Property.Physical tags — they describe measurable physical characteristics that drive simulation systems (material reactions, fluid dynamics, structural engineering, thermal propagation).**

### Physics.Density — Mass/Density Classification

```
UW.Physics.Density.Gas
UW.Physics.Density.Foam
UW.Physics.Density.Light
UW.Physics.Density.Medium
UW.Physics.Density.Heavy
UW.Physics.Density.UltraHeavy
```

### Physics.Friction — Surface Friction Behavior

```
UW.Physics.Friction.Frictionless
UW.Physics.Friction.Slick
UW.Physics.Friction.Low
UW.Physics.Friction.Normal
UW.Physics.Friction.High
UW.Physics.Friction.Grip
```

### Physics.Thermal — Thermal Properties

```
UW.Physics.Thermal.Conductor
UW.Physics.Thermal.Insulator
UW.Physics.Thermal.Resistant
UW.Physics.Thermal.MeltLow
UW.Physics.Thermal.MeltMedium
UW.Physics.Thermal.MeltHigh
UW.Physics.Thermal.MeltExtreme
UW.Physics.Thermal.Fireproof
UW.Physics.Thermal.Cryogenic
UW.Physics.Thermal.HeatSink
UW.Physics.Thermal.HeatSource
```

### Physics.Electrical — Electrical Properties

```
UW.Physics.Electrical.Conductor
UW.Physics.Electrical.Insulator
UW.Physics.Electrical.Semiconductor
UW.Physics.Electrical.Superconductor
UW.Physics.Electrical.Grounded
UW.Physics.Electrical.Charged
UW.Physics.Electrical.Static
```

### Physics.Optical — Light/Optics Properties

```
UW.Physics.Optical.Opaque
UW.Physics.Optical.Translucent
UW.Physics.Optical.Transparent
UW.Physics.Optical.Reflective
UW.Physics.Optical.Refractive
UW.Physics.Optical.Luminescent
UW.Physics.Optical.Phosphorescent
UW.Physics.Optical.Fluorescent
UW.Physics.Optical.UVReactive
UW.Physics.Optical.Iridescent
UW.Physics.Optical.Absorptive
```

### Physics.Acoustic — Sound Properties

```
UW.Physics.Acoustic.Resonant
UW.Physics.Acoustic.Dampening
UW.Physics.Acoustic.Reflective
UW.Physics.Acoustic.Absorptive
UW.Physics.Acoustic.Amplifying
UW.Physics.Acoustic.Insulating
```

### Physics.Fluid — Fluid/Gas Properties

```
UW.Physics.Fluid.Viscous
UW.Physics.Fluid.Thin
UW.Physics.Fluid.Gaseous
UW.Physics.Fluid.Permeable
UW.Physics.Fluid.Impermeable
UW.Physics.Fluid.Absorbent
UW.Physics.Fluid.Hydrophobic
UW.Physics.Fluid.Hydrophilic
UW.Physics.Fluid.Volatile
UW.Physics.Fluid.Soluble
UW.Physics.Fluid.Immiscible
```

### Physics.Structural — Structural Mechanics

```
UW.Physics.Structural.Rigid
UW.Physics.Structural.Flexible
UW.Physics.Structural.Brittle
UW.Physics.Structural.Ductile
UW.Physics.Structural.Tensile
UW.Physics.Structural.Compressive
UW.Physics.Structural.ShearResistant
UW.Physics.Structural.Elastic
UW.Physics.Structural.Plastic
```

### Physics.Surface — Surface Texture/Finish

```
UW.Physics.Surface.Smooth
UW.Physics.Surface.Rough
UW.Physics.Surface.Polished
UW.Physics.Surface.Matte
UW.Physics.Surface.Grooved
UW.Physics.Surface.Pitted
UW.Physics.Surface.Corrugated
UW.Physics.Surface.Granular
```

### Physics.Buoyancy — Buoyancy/Fluid Interaction

```
UW.Physics.Buoyancy.Sinks
UW.Physics.Buoyancy.Neutrally
UW.Physics.Buoyancy.Floats
UW.Physics.Buoyancy.Hovers
```

### Physics.Magnetism — Magnetic Properties

```
UW.Physics.Magnetism.Ferromagnetic
UW.Physics.Magnetism.Diamagnetic
UW.Physics.Magnetism.Paramagnetic
UW.Physics.Magnetism.Nonmagnetic
```

### Physics.Radioactivity — Radioactivity Levels

```
UW.Physics.Radioactivity.None
UW.Physics.Radioactivity.Low
UW.Physics.Radioactivity.Medium
UW.Physics.Radioactivity.High
UW.Physics.Radioactivity.Extreme
```

### Physics.Restitution — Bounciness / Energy Return

```
UW.Physics.Restitution.Inelastic
UW.Physics.Restitution.Low
UW.Physics.Restitution.Normal
UW.Physics.Restitution.High
UW.Physics.Restitution.SuperElastic
```

### Physics.Aerodynamics — Air Resistance / Drag

```
UW.Physics.Aerodynamics.Streamlined
UW.Physics.Aerodynamics.Bluff
UW.Physics.Aerodynamics.Flat
UW.Physics.Aerodynamics.Sail
UW.Physics.Aerodynamics.Tumbling
UW.Physics.Aerodynamics.Negligible
```

### Physics.StressResponse — How Material Fails Under Load

```
UW.Physics.StressResponse.Shatters
UW.Physics.StressResponse.Crumbles
UW.Physics.StressResponse.Bends
UW.Physics.StressResponse.Tears
UW.Physics.StressResponse.Splinters
UW.Physics.StressResponse.Deforms
UW.Physics.StressResponse.Withstands
```

---

## 25. UWReactionTags.h — Material Interactions & Reactions

**Path:** `Public/Physics/UWReactionTags.h`
**NEW file. Describes what happens when materials/elements interact. Enables Noita/TotK-style emergent material reactions. Each reaction tag describes a trigger condition or result.**

> **Design rationale:** In a universal world simulator, "wood + fire = burning wood" isn't hardcoded — it emerges from reaction tags. The simulation queries: "does this material have `Reaction.Trigger.Heat`?" + "does it have `Reaction.Combustible`?" → applies `Reaction.Result.Burns`.

### Reaction.Combustion — Fire/Heat Reactions

```
UW.Reaction.Combustion.Flammable
UW.Reaction.Combustion.Inflammable
UW.Reaction.Combustion.SelfIgniting
UW.Reaction.Combustion.Fireproof
UW.Reaction.Combustion.FireRetardant
UW.Reaction.Combustion.Explosive
UW.Reaction.Combustion.Smoldering
```

### Reaction.Corrosion — Decay/Degradation Reactions

```
UW.Reaction.Corrosion.Rustable
UW.Reaction.Corrosion.AcidVulnerable
UW.Reaction.Corrosion.AcidResistant
UW.Reaction.Corrosion.Oxidizable
UW.Reaction.Corrosion.Tarnishable
UW.Reaction.Corrosion.Rotting
UW.Reaction.Corrosion.Inert
```

### Reaction.PhaseChange — State-of-Matter Transitions

```
UW.Reaction.PhaseChange.Meltable
UW.Reaction.PhaseChange.Freezable
UW.Reaction.PhaseChange.Evaporable
UW.Reaction.PhaseChange.Condensable
UW.Reaction.PhaseChange.Sublimatable
UW.Reaction.PhaseChange.Solidifiable
```

### Reaction.Chemical — Chemical Interactions

```
UW.Reaction.Chemical.Acidic
UW.Reaction.Chemical.Alkaline
UW.Reaction.Chemical.Neutral
UW.Reaction.Chemical.Reactive
UW.Reaction.Chemical.Catalyst
UW.Reaction.Chemical.Toxic
UW.Reaction.Chemical.Solvent
UW.Reaction.Chemical.Precipitant
```

### Reaction.Weathering — Environmental Degradation

```
UW.Reaction.Weathering.WindErosion
UW.Reaction.Weathering.WaterErosion
UW.Reaction.Weathering.FreezeThaw
UW.Reaction.Weathering.UVDegradation
UW.Reaction.Weathering.SaltDamage
UW.Reaction.Weathering.MossGrowth
UW.Reaction.Weathering.Staining
```

### Reaction.Electrical — Electrical Interaction Results

```
UW.Reaction.Electrical.Conducts
UW.Reaction.Electrical.Arcs
UW.Reaction.Electrical.Shorts
UW.Reaction.Electrical.Grounds
UW.Reaction.Electrical.Melts
UW.Reaction.Electrical.Ignites
```

### Reaction.Water — Water Interaction Results

```
UW.Reaction.Water.Dissolves
UW.Reaction.Water.Absorbs
UW.Reaction.Water.Repels
UW.Reaction.Water.Corrodes
UW.Reaction.Water.Swells
UW.Reaction.Water.Weakens
UW.Reaction.Water.Conducts
UW.Reaction.Water.Extinguishes
```

### Reaction.Degradation — Long-Term Material Decay Processes

```
UW.Reaction.Degradation.Rusting
UW.Reaction.Degradation.Rotting
UW.Reaction.Degradation.Crumbling
UW.Reaction.Degradation.Fading
UW.Reaction.Degradation.Warping
UW.Reaction.Degradation.Peeling
UW.Reaction.Degradation.Tarnishing
UW.Reaction.Degradation.Splintering
UW.Reaction.Degradation.Pitting
```

---

## 26. UWBiologicalTags.h — Biological & Ecological Systems

**Path:** `Public/Ecology/UWBiologicalTags.h`
**NEW file. For Dwarf Fortress/RimWorld-level ecological simulation. Growth cycles, food chains, biome affinity, reproduction.**

### Bio.Growth — Organism Growth Lifecycle

```
UW.Bio.Growth.Seed
UW.Bio.Growth.Sprout
UW.Bio.Growth.Sapling
UW.Bio.Growth.Juvenile
UW.Bio.Growth.Mature
UW.Bio.Growth.Flowering
UW.Bio.Growth.Fruiting
UW.Bio.Growth.Aging
UW.Bio.Growth.Dying
UW.Bio.Growth.Dead
UW.Bio.Growth.Decaying
UW.Bio.Growth.Fossilized
```

### Bio.Ecosystem — Ecosystem Role

```
UW.Bio.Ecosystem.Producer
UW.Bio.Ecosystem.PrimaryConsumer
UW.Bio.Ecosystem.SecondaryConsumer
UW.Bio.Ecosystem.ApexPredator
UW.Bio.Ecosystem.Decomposer
UW.Bio.Ecosystem.Pollinator
UW.Bio.Ecosystem.Symbiont
UW.Bio.Ecosystem.Parasite
UW.Bio.Ecosystem.Scavenger
```

### Bio.Reproduction — Reproduction Methods

```
UW.Bio.Reproduction.Seeds
UW.Bio.Reproduction.Spores
UW.Bio.Reproduction.Eggs
UW.Bio.Reproduction.LiveBirth
UW.Bio.Reproduction.Budding
UW.Bio.Reproduction.Cloning
UW.Bio.Reproduction.Pollination
```

### Bio.Nutrition — Nutritional Classification

```
UW.Bio.Nutrition.Edible
UW.Bio.Nutrition.Inedible
UW.Bio.Nutrition.Poisonous
UW.Bio.Nutrition.Medicinal
UW.Bio.Nutrition.Hallucinogenic
UW.Bio.Nutrition.Nutritious
UW.Bio.Nutrition.Empty
UW.Bio.Nutrition.Spoiled
```

### Bio.Biome — Preferred Habitat

```
UW.Bio.Biome.Tropical
UW.Bio.Biome.Temperate
UW.Bio.Biome.Arid
UW.Bio.Biome.Arctic
UW.Bio.Biome.Aquatic
UW.Bio.Biome.Subterranean
UW.Bio.Biome.Volcanic
UW.Bio.Biome.Swamp
UW.Bio.Biome.Coastal
```

### Bio.Season — Seasonal Behavior

```
UW.Bio.Season.YearRound
UW.Bio.Season.SpringBloom
UW.Bio.Season.SummerPeak
UW.Bio.Season.AutumnHarvest
UW.Bio.Season.WinterDormant
UW.Bio.Season.Migratory
UW.Bio.Season.Hibernating
```

### Bio.Population — Population Dynamics

```
UW.Bio.Population.Thriving
UW.Bio.Population.Stable
UW.Bio.Population.Declining
UW.Bio.Population.Endangered
UW.Bio.Population.Extinct
UW.Bio.Population.Invasive
UW.Bio.Population.Overpopulated
```

### Bio.Soil — Terrain Fertility / Substrate

```
UW.Bio.Soil.Fertile
UW.Bio.Soil.Barren
UW.Bio.Soil.Rocky
UW.Bio.Soil.Sandy
UW.Bio.Soil.Muddy
UW.Bio.Soil.Frozen
UW.Bio.Soil.Contaminated
UW.Bio.Soil.Enriched
```

### Bio.BodyPlan — Creature Classification

```
UW.Bio.BodyPlan.Biped
UW.Bio.BodyPlan.Quadruped
UW.Bio.BodyPlan.Serpentine
UW.Bio.BodyPlan.Avian
UW.Bio.BodyPlan.Aquatic
UW.Bio.BodyPlan.Insectoid
UW.Bio.BodyPlan.Amorphous
UW.Bio.BodyPlan.Arboreal
UW.Bio.BodyPlan.Burrowing
```

---

## 27. UWEnergyTags.h — Energy & Power Systems

**Path:** `Public/Systems/UWEnergyTags.h`
**NEW file. For Factorio/Satisfactory/ONI-style power grid simulation. Energy source classification, power states, network topology.**

### Energy.Type — Energy Source Classification

```
UW.Energy.Type.Electrical
UW.Energy.Type.Thermal
UW.Energy.Type.Kinetic
UW.Energy.Type.Potential
UW.Energy.Type.Chemical
UW.Energy.Type.Nuclear
UW.Energy.Type.Solar
UW.Energy.Type.Wind
UW.Energy.Type.Hydro
UW.Energy.Type.Geothermal
UW.Energy.Type.Magical
UW.Energy.Type.Mechanical
```

### Energy.Role — Power Grid Role

```
UW.Energy.Role.Generator
UW.Energy.Role.Consumer
UW.Energy.Role.Storage
UW.Energy.Role.Transformer
UW.Energy.Role.Conduit
UW.Energy.Role.Switch
UW.Energy.Role.Regulator
UW.Energy.Role.Relay
```

### Energy.State — Current Power State

```
UW.Energy.State.Generating
UW.Energy.State.Consuming
UW.Energy.State.Storing
UW.Energy.State.Transmitting
UW.Energy.State.Idle
UW.Energy.State.Overloaded
UW.Energy.State.Depleted
UW.Energy.State.Charging
UW.Energy.State.Discharging
```

### Energy.Connection — Connection Type

```
UW.Energy.Connection.Wired
UW.Energy.Connection.Wireless
UW.Energy.Connection.Piped
UW.Energy.Connection.Adjacent
UW.Energy.Connection.Broadcast
```

### Energy.Capacity — Capacity Tier

```
UW.Energy.Capacity.Tiny
UW.Energy.Capacity.Small
UW.Energy.Capacity.Medium
UW.Energy.Capacity.Large
UW.Energy.Capacity.Massive
UW.Energy.Capacity.Infinite
```

---

## 28. UWSpatialTags.h — Spatial & Geometric Classification

**Path:** `Public/Spatial/UWSpatialTags.h`
**NEW file. How objects occupy and relate to space. Used by construction systems, AI spatial reasoning, and physics.**

### Spatial.Shape — Shape Classification

```
UW.Spatial.Shape.Flat
UW.Spatial.Shape.Curved
UW.Spatial.Shape.Pointed
UW.Spatial.Shape.Spherical
UW.Spatial.Shape.Cylindrical
UW.Spatial.Shape.Cubic
UW.Spatial.Shape.Pyramidal
UW.Spatial.Shape.Irregular
UW.Spatial.Shape.Conical
```

### Spatial.Volume — Volume Classification

```
UW.Spatial.Volume.Solid
UW.Spatial.Volume.Hollow
UW.Spatial.Volume.Perforated
UW.Spatial.Volume.Skeletal
UW.Spatial.Volume.Portal
```

### Spatial.Orientation — Default Orientation

```
UW.Spatial.Orientation.Vertical
UW.Spatial.Orientation.Horizontal
UW.Spatial.Orientation.Diagonal
UW.Spatial.Orientation.Inverted
UW.Spatial.Orientation.FreeForm
```

### Spatial.Symmetry — Symmetry Classification

```
UW.Spatial.Symmetry.Bilateral
UW.Spatial.Symmetry.Radial
UW.Spatial.Symmetry.Asymmetric
```

### Spatial.Connectivity — How Objects Connect to Others

```
UW.Spatial.Connectivity.Standalone
UW.Spatial.Connectivity.Connected
UW.Spatial.Connectivity.Networked
UW.Spatial.Connectivity.Stackable
UW.Spatial.Connectivity.Nested
UW.Spatial.Connectivity.Tiled
UW.Spatial.Connectivity.Modular
```

### Spatial.Scale — Relative Scale to Player

```
UW.Spatial.Scale.Microscopic
UW.Spatial.Scale.Handheld
UW.Spatial.Scale.Furniture
UW.Spatial.Scale.Room
UW.Spatial.Scale.Building
UW.Spatial.Scale.District
UW.Spatial.Scale.Landscape
```

---

## 29. UWConstructionTags.h — Construction & Structural Engineering

**Path:** `Public/Construction/UWConstructionTags.h`
**NEW file. For Valheim/Rust/Medieval Engineers-level building systems. Structural roles, snap systems, load mechanics.**

### Construction.Role — Structural Role

```
UW.Construction.Role.Foundation
UW.Construction.Role.Support
UW.Construction.Role.Span
UW.Construction.Role.LoadBearing
UW.Construction.Role.Decorative
UW.Construction.Role.Enclosure
UW.Construction.Role.Partition
UW.Construction.Role.Roofing
UW.Construction.Role.Flooring
```

### Construction.Snap — Snap Point Classification

```
UW.Construction.Snap.Grid
UW.Construction.Snap.Edge
UW.Construction.Snap.Corner
UW.Construction.Snap.Center
UW.Construction.Snap.Socket
UW.Construction.Snap.FreePlace
```

### Construction.Integrity — Structural Integrity Tier

```
UW.Construction.Integrity.Fragile
UW.Construction.Integrity.Weak
UW.Construction.Integrity.Normal
UW.Construction.Integrity.Strong
UW.Construction.Integrity.Reinforced
UW.Construction.Integrity.Indestructible
```

### Construction.Requirement — Building Requirements

```
UW.Construction.Requirement.Foundation
UW.Construction.Requirement.Support
UW.Construction.Requirement.Adjacent
UW.Construction.Requirement.Grounded
UW.Construction.Requirement.Covered
UW.Construction.Requirement.Powered
UW.Construction.Requirement.Workbench
```

### Construction.Mode — Building Mode Classification

```
UW.Construction.Mode.Placement
UW.Construction.Mode.Rotation
UW.Construction.Mode.Scaling
UW.Construction.Mode.Painting
UW.Construction.Mode.Demolition
UW.Construction.Mode.Blueprint
UW.Construction.Mode.Copy
```

---

## 30. UWCameraTags.h — Camera, View & Rendering

**Path:** `Public/Camera/UWCameraTags.h`
**NEW file. Camera perspective modes, post-processing classification, LOD hints.**

### Camera.Mode — Camera Perspective

```
UW.Camera.Mode.FirstPerson
UW.Camera.Mode.ThirdPerson
UW.Camera.Mode.ThirdPersonClose
UW.Camera.Mode.TopDown
UW.Camera.Mode.Isometric
UW.Camera.Mode.SideScroll
UW.Camera.Mode.Cinematic
UW.Camera.Mode.FreeCam
UW.Camera.Mode.Orbital
UW.Camera.Mode.SecurityCam
UW.Camera.Mode.DeathCam
UW.Camera.Mode.SpectatorFree
UW.Camera.Mode.SpectatorFollow
```

### Camera.PostProcess — Post-Processing Hints

```
UW.Camera.PostProcess.Normal
UW.Camera.PostProcess.NightVision
UW.Camera.PostProcess.ThermalVision
UW.Camera.PostProcess.XRay
UW.Camera.PostProcess.Drunk
UW.Camera.PostProcess.Underwater
UW.Camera.PostProcess.Damaged
UW.Camera.PostProcess.Fear
UW.Camera.PostProcess.Death
UW.Camera.PostProcess.Flashback
UW.Camera.PostProcess.DreamSequence
```

### Camera.LOD — Level of Detail Classification

```
UW.Camera.LOD.Ultra
UW.Camera.LOD.High
UW.Camera.LOD.Medium
UW.Camera.LOD.Low
UW.Camera.LOD.Billboard
UW.Camera.LOD.Culled
```

---

## 31. UWAnimationTags.h — Animation State Classification

**Path:** `Public/Animation/UWAnimationTags.h`
**NEW file. Tags for animation montage states, transitions, IK hints, and locomotion blending.**

### Anim.Montage — Montage State Classification

```
UW.Anim.Montage.Attack.Light
UW.Anim.Montage.Attack.Heavy
UW.Anim.Montage.Attack.Combo
UW.Anim.Montage.Attack.Special
UW.Anim.Montage.Hit.Light
UW.Anim.Montage.Hit.Heavy
UW.Anim.Montage.Hit.Knockback
UW.Anim.Montage.Hit.Stagger
UW.Anim.Montage.Death.Forward
UW.Anim.Montage.Death.Backward
UW.Anim.Montage.Death.Left
UW.Anim.Montage.Death.Right
UW.Anim.Montage.Interact
UW.Anim.Montage.Emote
UW.Anim.Montage.Ability
UW.Anim.Montage.Reload
UW.Anim.Montage.Equip
UW.Anim.Montage.Unequip
```

### Anim.Transition — Locomotion Transition Types

```
UW.Anim.Transition.StartMoving
UW.Anim.Transition.StopMoving
UW.Anim.Transition.DirectionChange
UW.Anim.Transition.SpeedChange
UW.Anim.Transition.StanceChange
UW.Anim.Transition.Landing
UW.Anim.Transition.Takeoff
UW.Anim.Transition.MountEnter
UW.Anim.Transition.MountExit
```

### Anim.IK — Inverse Kinematics Hints

```
UW.Anim.IK.FootPlacement
UW.Anim.IK.HandGrip
UW.Anim.IK.HeadLookAt
UW.Anim.IK.AimOffset
UW.Anim.IK.WallLean
UW.Anim.IK.LedgeGrab
UW.Anim.IK.ObjectHold
```

### Anim.Layer — Animation Layer Identifiers

```
UW.Anim.Layer.Base
UW.Anim.Layer.UpperBody
UW.Anim.Layer.LowerBody
UW.Anim.Layer.FullBody
UW.Anim.Layer.Additive
UW.Anim.Layer.Face
UW.Anim.Layer.Hands
```

---

## 32. UWVFXTags.h — Visual Effects Classification

**Path:** `Public/VFX/UWVFXTags.h`
**NEW file. Particle system types, decal classification, screen effects, weather VFX — goes beyond the shallow Category.Effect section.**

### VFX.Particle — Particle System Types

```
UW.VFX.Particle.Smoke
UW.VFX.Particle.Fire
UW.VFX.Particle.Spark
UW.VFX.Particle.Dust
UW.VFX.Particle.Debris
UW.VFX.Particle.Rain
UW.VFX.Particle.Snow
UW.VFX.Particle.Fog
UW.VFX.Particle.Steam
UW.VFX.Particle.Blood
UW.VFX.Particle.Magic
UW.VFX.Particle.Electricity
UW.VFX.Particle.Bubble
UW.VFX.Particle.Leaf
UW.VFX.Particle.Ember
UW.VFX.Particle.Ash
UW.VFX.Particle.Confetti
UW.VFX.Particle.Pollen
UW.VFX.Particle.Firefly
```

### VFX.Decal — Decal Types

```
UW.VFX.Decal.Blood
UW.VFX.Decal.Scorch
UW.VFX.Decal.Crack
UW.VFX.Decal.Footprint
UW.VFX.Decal.BulletHole
UW.VFX.Decal.Scratch
UW.VFX.Decal.Splatter
UW.VFX.Decal.Stain
UW.VFX.Decal.Moss
UW.VFX.Decal.Frost
UW.VFX.Decal.Puddle
UW.VFX.Decal.OilSlick
```

### VFX.Screen — Screen-Space Effects

```
UW.VFX.Screen.Bloom
UW.VFX.Screen.MotionBlur
UW.VFX.Screen.ChromaticAberration
UW.VFX.Screen.Vignette
UW.VFX.Screen.FilmGrain
UW.VFX.Screen.ScreenShake
UW.VFX.Screen.FlashBang
UW.VFX.Screen.DamageIndicator
UW.VFX.Screen.HealIndicator
UW.VFX.Screen.LevelUpFlash
```

### VFX.Environment — Environment Visual Effects

```
UW.VFX.Environment.GodRays
UW.VFX.Environment.VolumetricFog
UW.VFX.Environment.HeatDistortion
UW.VFX.Environment.Caustics
UW.VFX.Environment.Aurora
UW.VFX.Environment.Lightning
UW.VFX.Environment.Rainbow
UW.VFX.Environment.Sandstorm
UW.VFX.Environment.Blizzard
```

---

## 33. UWPersistenceTags.h — Save & Persistence System

**Path:** `Public/Core/UWPersistenceTags.h`
**NEW file. Persistence scope, save priority, and serialization hints for world state.**

### Persistence.Scope — What Persists Where

```
UW.Persistence.Scope.Session
UW.Persistence.Scope.World
UW.Persistence.Scope.Player
UW.Persistence.Scope.Global
UW.Persistence.Scope.Temporary
```

### Persistence.Priority — Save Priority

```
UW.Persistence.Priority.Critical
UW.Persistence.Priority.High
UW.Persistence.Priority.Normal
UW.Persistence.Priority.Low
UW.Persistence.Priority.NeverSave
```

### Persistence.Serialization — Serialization Hints

```
UW.Persistence.Serialization.Full
UW.Persistence.Serialization.Delta
UW.Persistence.Serialization.Reference
UW.Persistence.Serialization.Procedural
UW.Persistence.Serialization.Transient
```

### Persistence.Lifecycle — Data Lifecycle

```
UW.Persistence.Lifecycle.Created
UW.Persistence.Lifecycle.Modified
UW.Persistence.Lifecycle.Deleted
UW.Persistence.Lifecycle.Archived
UW.Persistence.Lifecycle.Restored
```

---

## 34. UWTutorialTags.h — Tutorial & Onboarding

**Path:** `Public/UI/UWTutorialTags.h`
**NEW file. Tutorial progression, hint types, and onboarding system.**

### Tutorial.Phase — Tutorial Progression

```
UW.Tutorial.Phase.Welcome
UW.Tutorial.Phase.Movement
UW.Tutorial.Phase.Camera
UW.Tutorial.Phase.Interaction
UW.Tutorial.Phase.Combat
UW.Tutorial.Phase.Inventory
UW.Tutorial.Phase.Crafting
UW.Tutorial.Phase.Building
UW.Tutorial.Phase.Social
UW.Tutorial.Phase.Advanced
UW.Tutorial.Phase.Complete
```

### Tutorial.Hint — Hint Classification

```
UW.Tutorial.Hint.Tooltip
UW.Tutorial.Hint.WorldMarker
UW.Tutorial.Hint.ScreenPrompt
UW.Tutorial.Hint.VoiceOver
UW.Tutorial.Hint.GhostDemo
UW.Tutorial.Hint.HighlightUI
UW.Tutorial.Hint.HighlightWorld
```

### Tutorial.State — Tutorial Step State

```
UW.Tutorial.State.Locked
UW.Tutorial.State.Available
UW.Tutorial.State.Active
UW.Tutorial.State.Complete
UW.Tutorial.State.Skipped
```

---

## 35. UWCraftingTags.h — Crafting & Recipe System

**Path:** `Public/Crafting/UWCraftingTags.h`
**NEW file. For Minecraft/Valheim-level crafting systems. Workstation types, processing chains, quality tiers.**

### Crafting.Station — Workstation Requirement

```
UW.Crafting.Station.Hand
UW.Crafting.Station.Workbench
UW.Crafting.Station.Forge
UW.Crafting.Station.Anvil
UW.Crafting.Station.Smelter
UW.Crafting.Station.Loom
UW.Crafting.Station.AlchemyLab
UW.Crafting.Station.Kiln
UW.Crafting.Station.SawMill
UW.Crafting.Station.Kitchen
UW.Crafting.Station.EnchantingTable
UW.Crafting.Station.StoneCutter
```

### Crafting.Process — Processing Type

```
UW.Crafting.Process.Assemble
UW.Crafting.Process.Smelt
UW.Crafting.Process.Forge
UW.Crafting.Process.Weave
UW.Crafting.Process.Brew
UW.Crafting.Process.Cook
UW.Crafting.Process.Carve
UW.Crafting.Process.Grind
UW.Crafting.Process.Distill
UW.Crafting.Process.Dye
UW.Crafting.Process.Tan
UW.Crafting.Process.Enchant
```

### Crafting.Quality — Crafted Item Quality

```
UW.Crafting.Quality.Crude
UW.Crafting.Quality.Poor
UW.Crafting.Quality.Standard
UW.Crafting.Quality.Fine
UW.Crafting.Quality.Superior
UW.Crafting.Quality.Masterwork
UW.Crafting.Quality.Legendary
```

### Crafting.Tier — Recipe Difficulty Tier

```
UW.Crafting.Tier.Basic
UW.Crafting.Tier.Intermediate
UW.Crafting.Tier.Advanced
UW.Crafting.Tier.Expert
UW.Crafting.Tier.Master
```

---

## 36. UWTimeTags.h — Temporal & Duration Classification

**Path:** `Public/Core/UWTimeTags.h`
**NEW file. Duration classification, temporal scope, scheduling for NPC routines and effect lifetimes.**

### Time.Duration — Effect/Event Duration

```
UW.Time.Duration.Instant
UW.Time.Duration.Brief
UW.Time.Duration.Short
UW.Time.Duration.Medium
UW.Time.Duration.Long
UW.Time.Duration.Extended
UW.Time.Duration.Permanent
```

### Time.Frequency — Repetition Frequency

```
UW.Time.Frequency.Once
UW.Time.Frequency.Rare
UW.Time.Frequency.Occasional
UW.Time.Frequency.Regular
UW.Time.Frequency.Frequent
UW.Time.Frequency.Continuous
```

### Time.Schedule — NPC Schedule Periods

```
UW.Time.Schedule.EarlyMorning
UW.Time.Schedule.Morning
UW.Time.Schedule.Midday
UW.Time.Schedule.Afternoon
UW.Time.Schedule.Evening
UW.Time.Schedule.Night
UW.Time.Schedule.LateNight
UW.Time.Schedule.Weekend
UW.Time.Schedule.Holiday
UW.Time.Schedule.Any
```

### Time.Trigger — Temporal Trigger Conditions

```
UW.Time.Trigger.OnSpawn
UW.Time.Trigger.OnDeath
UW.Time.Trigger.OnDawn
UW.Time.Trigger.OnDusk
UW.Time.Trigger.OnInterval
UW.Time.Trigger.OnDelay
UW.Time.Trigger.OnSeasonChange
UW.Time.Trigger.OnMoonPhase
```

---

## 37. UWLogicTags.h — Logic & Conditional Systems

**Path:** `Public/Core/UWLogicTags.h`
**NEW file. Logic gates, signal states, conditional triggers, and flow control — enables Redstone/Factorio-style wiring via tags.**

### Logic.Gate — Combinational & Sequential Gates

```
UW.Logic.Gate.AND
UW.Logic.Gate.OR
UW.Logic.Gate.NOT
UW.Logic.Gate.XOR
UW.Logic.Gate.NAND
UW.Logic.Gate.NOR
UW.Logic.Gate.XNOR
UW.Logic.Gate.FlipFlop
UW.Logic.Gate.Latch
UW.Logic.Gate.Counter
UW.Logic.Gate.Timer
UW.Logic.Gate.Comparator
UW.Logic.Gate.Sequencer
UW.Logic.Gate.Multiplexer
UW.Logic.Gate.Demultiplexer
```

### Logic.Signal — Signal States

```
UW.Logic.Signal.High
UW.Logic.Signal.Low
UW.Logic.Signal.Pulse
UW.Logic.Signal.Rising
UW.Logic.Signal.Falling
UW.Logic.Signal.Toggle
```

### Logic.Condition — Conditional Evaluation Tags

```
UW.Logic.Condition.IfTrue
UW.Logic.Condition.IfFalse
UW.Logic.Condition.IfEquals
UW.Logic.Condition.IfGreater
UW.Logic.Condition.IfLess
UW.Logic.Condition.IfContains
UW.Logic.Condition.IfEmpty
UW.Logic.Condition.IfFull
UW.Logic.Condition.IfNear
UW.Logic.Condition.IfFar
UW.Logic.Condition.IfDay
UW.Logic.Condition.IfNight
UW.Logic.Condition.IfRaining
UW.Logic.Condition.IfPowered
UW.Logic.Condition.IfLocked
UW.Logic.Condition.IfOccupied
```

### Logic.Trigger — Event Trigger Classification

```
UW.Logic.Trigger.OnEnter
UW.Logic.Trigger.OnExit
UW.Logic.Trigger.OnOverlap
UW.Logic.Trigger.OnSignal
UW.Logic.Trigger.OnTimer
UW.Logic.Trigger.OnThreshold
UW.Logic.Trigger.OnStateChange
UW.Logic.Trigger.OnDestroy
UW.Logic.Trigger.OnCreate
UW.Logic.Trigger.OnActivate
UW.Logic.Trigger.OnDeactivate
```

### Logic.Flow — Flow Control Classification

```
UW.Logic.Flow.Branch
UW.Logic.Flow.Merge
UW.Logic.Flow.Split
UW.Logic.Flow.Loop
UW.Logic.Flow.Delay
UW.Logic.Flow.Gate
UW.Logic.Flow.Throttle
UW.Logic.Flow.Debounce
UW.Logic.Flow.Queue
UW.Logic.Flow.Stack
```

---

## 38. UWInformationTags.h — Information & Knowledge

**Path:** `Public/Core/UWInformationTags.h`
**NEW file. Classifies objects that carry information — books, scrolls, maps, inscriptions. Essential for NPC knowledge discovery and lore systems.**

### Info.Medium — Information Carrier Type

```
UW.Info.Medium.Text
UW.Info.Medium.Image
UW.Info.Medium.Audio
UW.Info.Medium.Map
UW.Info.Medium.Blueprint
UW.Info.Medium.Recipe
UW.Info.Medium.Scroll
UW.Info.Medium.Inscription
UW.Info.Medium.Glyph
UW.Info.Medium.Hologram
UW.Info.Medium.Signal
```

### Info.Language — Language/Encoding Classification

```
UW.Info.Language.Common
UW.Info.Language.Ancient
UW.Info.Language.Encrypted
UW.Info.Language.Coded
UW.Info.Language.Musical
UW.Info.Language.Gestural
UW.Info.Language.Pheromonal
UW.Info.Language.Telepathic
UW.Info.Language.Unknown
```

### Info.Domain — Knowledge Domain

```
UW.Info.Domain.Geography
UW.Info.Domain.History
UW.Info.Domain.Science
UW.Info.Domain.Magic
UW.Info.Domain.Combat
UW.Info.Domain.Trade
UW.Info.Domain.Diplomacy
UW.Info.Domain.Religion
UW.Info.Domain.Nature
UW.Info.Domain.Technology
UW.Info.Domain.Culture
UW.Info.Domain.Law
```

### Info.Access — Information Access Level

```
UW.Info.Access.Public
UW.Info.Access.Private
UW.Info.Access.Restricted
UW.Info.Access.Sacred
UW.Info.Access.Forbidden
UW.Info.Access.Lost
UW.Info.Access.Discovered
UW.Info.Access.Shared
```

### Info.Reliability — Information Trustworthiness

```
UW.Info.Reliability.Verified
UW.Info.Reliability.Rumor
UW.Info.Reliability.Legend
UW.Info.Reliability.Propaganda
UW.Info.Reliability.Classified
UW.Info.Reliability.Outdated
UW.Info.Reliability.Falsified
```

---

## 39. UWProcGenTags.h — Procedural Generation Classification

**Path:** `Public/Core/UWProcGenTags.h`
**NEW file. Tag-based control of procedural generation pipelines — method selection, constraints, scope, and distribution.**

### ProcGen.Method — Generation Algorithm

```
UW.ProcGen.Method.WFC
UW.ProcGen.Method.Perlin
UW.ProcGen.Method.Voronoi
UW.ProcGen.Method.BSP
UW.ProcGen.Method.Cellular
UW.ProcGen.Method.LSystem
UW.ProcGen.Method.MarchingCubes
UW.ProcGen.Method.Poisson
UW.ProcGen.Method.DiamondSquare
UW.ProcGen.Method.Midpoint
UW.ProcGen.Method.Erosion
UW.ProcGen.Method.AgentBased
```

### ProcGen.Constraint — Generation Constraints

```
UW.ProcGen.Constraint.Symmetry
UW.ProcGen.Constraint.Connectivity
UW.ProcGen.Constraint.Density
UW.ProcGen.Constraint.Spacing
UW.ProcGen.Constraint.Gradient
UW.ProcGen.Constraint.Boundary
UW.ProcGen.Constraint.Exclusion
UW.ProcGen.Constraint.Adjacency
UW.ProcGen.Constraint.Alignment
UW.ProcGen.Constraint.MinDistance
UW.ProcGen.Constraint.MaxDistance
```

### ProcGen.Scope — What Is Being Generated

```
UW.ProcGen.Scope.World
UW.ProcGen.Scope.Region
UW.ProcGen.Scope.Chunk
UW.ProcGen.Scope.Building
UW.ProcGen.Scope.Room
UW.ProcGen.Scope.Detail
UW.ProcGen.Scope.Vegetation
UW.ProcGen.Scope.Population
UW.ProcGen.Scope.Path
UW.ProcGen.Scope.Dungeon
UW.ProcGen.Scope.Cave
UW.ProcGen.Scope.River
UW.ProcGen.Scope.Coastline
```

### ProcGen.Phase — Generation Pipeline Phase

```
UW.ProcGen.Phase.Terrain
UW.ProcGen.Phase.Structure
UW.ProcGen.Phase.Vegetation
UW.ProcGen.Phase.Population
UW.ProcGen.Phase.Detail
UW.ProcGen.Phase.Lighting
UW.ProcGen.Phase.Navigation
UW.ProcGen.Phase.Validation
```

### ProcGen.Quality — Output Quality Tier

```
UW.ProcGen.Quality.Draft
UW.ProcGen.Quality.Preview
UW.ProcGen.Quality.Production
UW.ProcGen.Quality.Cinematic
```

### ProcGen.Seed — Seed Strategy

```
UW.ProcGen.Seed.Random
UW.ProcGen.Seed.Fixed
UW.ProcGen.Seed.Incremental
UW.ProcGen.Seed.Derived
UW.ProcGen.Seed.PlayerBased
```

### ProcGen.Distribution — Placement Distribution Pattern

```
UW.ProcGen.Distribution.Uniform
UW.ProcGen.Distribution.Clustered
UW.ProcGen.Distribution.Scattered
UW.ProcGen.Distribution.Linear
UW.ProcGen.Distribution.Radial
UW.ProcGen.Distribution.NoiseWeighted
UW.ProcGen.Distribution.BiomeWeighted
UW.ProcGen.Distribution.ElevationWeighted
```

---

## 40. UWSocialTags.h — Deep Social Simulation

**Path:** `Public/Core/UWSocialTags.h`
**NEW file. DF/CK3-inspired personality values, facets, opinion tracking, and social status. Feeds AI Tier 3-4 (Strategic/Reflective) for emergent social dynamics.**

### Social.Value — Core NPC Values (what they care about)

```
UW.Social.Value.Family
UW.Social.Value.Friendship
UW.Social.Value.Loyalty
UW.Social.Value.Honor
UW.Social.Value.Justice
UW.Social.Value.Truth
UW.Social.Value.Freedom
UW.Social.Value.Power
UW.Social.Value.Wealth
UW.Social.Value.Knowledge
UW.Social.Value.Creativity
UW.Social.Value.Nature
UW.Social.Value.Tradition
UW.Social.Value.Progress
UW.Social.Value.Faith
UW.Social.Value.Craftsmanship
UW.Social.Value.Martial
UW.Social.Value.Commerce
UW.Social.Value.Hedonism
UW.Social.Value.Stoicism
```

### Social.Facet — Personality Facets (behavioral tendencies)

```
UW.Social.Facet.Anxiety
UW.Social.Facet.Anger
UW.Social.Facet.Depression
UW.Social.Facet.Confidence
UW.Social.Facet.Curiosity
UW.Social.Facet.Empathy
UW.Social.Facet.Assertiveness
UW.Social.Facet.Compliance
UW.Social.Facet.Orderliness
UW.Social.Facet.Imagination
UW.Social.Facet.Modesty
UW.Social.Facet.Trust
UW.Social.Facet.Gregariousness
UW.Social.Facet.Excitement
UW.Social.Facet.Activity
UW.Social.Facet.Altruism
UW.Social.Facet.Vulnerability
UW.Social.Facet.Immoderation
UW.Social.Facet.Dutifulness
UW.Social.Facet.Cautiousness
```

### Social.Opinion — Relationship Opinion Tags

```
UW.Social.Opinion.Admiration
UW.Social.Opinion.Respect
UW.Social.Opinion.Trust
UW.Social.Opinion.Fear
UW.Social.Opinion.Contempt
UW.Social.Opinion.Envy
UW.Social.Opinion.Gratitude
UW.Social.Opinion.Grudge
UW.Social.Opinion.Indifference
UW.Social.Opinion.Loyalty
UW.Social.Opinion.Rivalry
UW.Social.Opinion.Mentorship
```

### Social.OpinionSource — What Caused the Opinion

```
UW.Social.OpinionSource.GiftReceived
UW.Social.OpinionSource.InsultReceived
UW.Social.OpinionSource.CombatAlly
UW.Social.OpinionSource.CombatEnemy
UW.Social.OpinionSource.TradePartner
UW.Social.OpinionSource.BetrayedBy
UW.Social.OpinionSource.SavedBy
UW.Social.OpinionSource.SharedMeal
UW.Social.OpinionSource.SharedQuest
UW.Social.OpinionSource.Rumor
UW.Social.OpinionSource.FirstImpression
UW.Social.OpinionSource.FamilyTie
UW.Social.OpinionSource.ReligionShared
UW.Social.OpinionSource.CrimeWitnessed
```

### Social.Status — Social Standing

```
UW.Social.Status.Outcast
UW.Social.Status.Commoner
UW.Social.Status.Respected
UW.Social.Status.Honored
UW.Social.Status.Noble
UW.Social.Status.Leader
UW.Social.Status.Elder
UW.Social.Status.Outsider
UW.Social.Status.Newcomer
UW.Social.Status.Apprentice
UW.Social.Status.Master
UW.Social.Status.Legend
```

---

## Tag Count Summary

| File | Section | Count |
|------|---------|-------|
| UWGameplayTags.h | State.Character | 10 |
| | State.Movement | 20 |
| | State.Combat | 23 |
| | State.Primitive | 14 |
| | State.World | 16 |
| | State.Match | 9 |
| | State.UI | 11 |
| | Score | 22 |
| | Context.Kill | 16 |
| | Slot | 25 |
| | Damage | 27 |
| | Modifier | 12 |
| | Team | 10 |
| | Input.Action | 22 |
| **Subtotal** | | **237** |
| UWTaxonomyTags.h | Category.Natural | 38 |
| | Category.Structure | 20 |
| | Category.Furniture | 17 |
| | Category.Prop | 32 |
| | Category.Mechanical | 15 |
| | Category.Lighting | 11 |
| | Category.Vehicle | 16 |
| | Category.Creature | 15 |
| | Category.Weapon | 22 |
| | Category.Clothing | 18 |
| | Category.Consumable | 13 |
| | Category.Resource | 13 |
| | Category.Effect | 10 |
| | Taxonomy.Material | 23 |
| | Taxonomy.Function | 26 |
| | Taxonomy.Size | 6 |
| | Taxonomy.Style | 20 |
| | Taxonomy.Condition | 10 |
| | Taxonomy.Rarity | 7 |
| **Subtotal** | | **332** |
| UWPropertyTags.h | Property.Physical | 23 |
| | Property.Inventory | 14 |
| | Property.Combat | 12 |
| | Property.Economy | 8 |
| | Property.Social | 13 |
| | Property.Environment | 14 |
| | Property.Visual | 11 |
| | Property.Material | 14 |
| | Property.Audio | 6 |
| **Subtotal** | | **115** |
| UWSignalTags.h | Signal.Combat | 20 |
| | Signal.Inventory | 12 |
| | Signal.Scoring | 7 |
| | Signal.Quest | 11 |
| | Signal.Movement | 14 |
| | Signal.Interaction | 9 |
| | Signal.Environment | 18 |
| | Signal.Social | 16 |
| | Signal.AI | 18 |
| | Signal.Match | 15 |
| | Signal.Economy | 10 |
| | Signal.Progression | 11 |
| | Signal.Vehicle | 7 |
| | Signal.Building | 6 |
| | Signal.Survival | 11 |
| **Subtotal** | | **185** |
| UWAITags.h | Brain | 17 |
| | AI.Emotion | 20 |
| | AI.Disposition | 14 |
| | AI.Role | 29 |
| | AI.AlertState | 8 |
| | AI.Personality | 20 |
| | AI.Perception | 16 |
| | AI.Memory | 13 |
| | AI.Behavior | 30 |
| **Subtotal** | | **167** |
| UWAbilityTags.h | Ability | 37 |
| | Effect | 35 |
| | Attribute | 33 |
| | Cooldown | 8 |
| **Subtotal** | | **113** |
| UWEnvironmentTags.h | Environment.Weather | 18 |
| | Environment.TimeOfDay | 8 |
| | Environment.Season | 6 |
| | Environment.Biome | 19 |
| | Environment.Condition | 16 |
| | Environment.Light | 6 |
| **Subtotal** | | **73** |
| UWInteractionTags.h | Interaction.Type | 42 |
| | Interaction.Requirement | 14 |
| **Subtotal** | | **56** |
| UWPresetTags.h | Preset.* | 62 |
| **Subtotal** | | **62** |
| UWModuleTags.h | Module | 38 |
| | Genre | 26 |
| **Subtotal** | | **64** |
| UWQuestTags.h | Quest.Type | 18 |
| | Quest.Objective | 20 |
| | Quest.Status | 8 |
| | Quest.Reward | 10 |
| | Achievement | 9 |
| **Subtotal** | | **65** |
| UWNavigationTags.h | Zone | 22 |
| | Nav.Point | 16 |
| | Nav.Link | 10 |
| | Landmark | 14 |
| **Subtotal** | | **62** |
| UWActionTags.h | Action.Combat | 25 |
| | Action.Social | 20 |
| | Action.Movement | 15 |
| | Action.Interaction | 15 |
| | Action.Self | 12 |
| **Subtotal** | | **87** |
| UWStrategyTags.h | Strategy | 16 |
| | Goal | 38 |
| **Subtotal** | | **54** |
| UWFactionTags.h | Faction | 17 |
| | Reputation | 8 |
| | Social.Relationship | 16 |
| | Social.Ownership | 7 |
| **Subtotal** | | **48** |
| UWAffordanceTags.h | Affordance.Grasp | 10 |
| | Affordance.Traverse | 13 |
| | Affordance.Contain | 5 |
| | Affordance.Transform | 18 |
| | Affordance.Consume | 6 |
| | Affordance.Activate | 12 |
| | Affordance.Provide | 11 |
| | Affordance.Satisfy | 10 |
| | Affordance.Social | 6 |
| **Subtotal** | | **91** |
| UWNeedTags.h | Need.Physiological | 7 |
| | Need.Safety | 6 |
| | Need.Social | 6 |
| | Need.Esteem | 6 |
| | Need.Growth | 4 |
| | Need.Drive | 8 |
| **Subtotal** | | **37** |
| UWAudioTags.h | Audio.Surface | 16 |
| | Audio.Reverb | 11 |
| | Audio.Category | 8 |
| **Subtotal** | | **35** |
| UWNetTags.h | Net.Priority | 5 |
| | Net.Relevancy | 6 |
| | Net.Authority | 4 |
| | Net.Dormancy | 3 |
| **Subtotal** | | **18** |
| UWAccessibilityTags.h | Accessibility.Audio | 5 |
| | Accessibility.Visual | 8 |
| | Accessibility.Input | 8 |
| | Accessibility.Gameplay | 6 |
| **Subtotal** | | **27** |
| UWContentRatingTags.h | ContentRating.* | 23 |
| **Subtotal** | | **23** |
| UWGameModeTags.h | GameMode.* | 30 |
| **Subtotal** | | **30** |
| UWUGCTags.h | UGC.* | 22 |
| **Subtotal** | | **22** |
| UWPhysicsTags.h | Physics.Density | 6 |
| | Physics.Friction | 6 |
| | Physics.Thermal | 11 |
| | Physics.Electrical | 7 |
| | Physics.Optical | 11 |
| | Physics.Acoustic | 6 |
| | Physics.Fluid | 11 |
| | Physics.Structural | 9 |
| | Physics.Surface | 8 |
| | Physics.Buoyancy | 4 |
| | Physics.Magnetism | 4 |
| | Physics.Radioactivity | 5 |
| | Physics.Restitution | 5 |
| | Physics.Aerodynamics | 6 |
| | Physics.StressResponse | 7 |
| **Subtotal** | | **106** |
| UWReactionTags.h | Reaction.Combustion | 7 |
| | Reaction.Corrosion | 7 |
| | Reaction.PhaseChange | 6 |
| | Reaction.Chemical | 8 |
| | Reaction.Weathering | 7 |
| | Reaction.Electrical | 6 |
| | Reaction.Water | 8 |
| | Reaction.Degradation | 9 |
| **Subtotal** | | **58** |
| UWBiologicalTags.h | Bio.Growth | 12 |
| | Bio.Ecosystem | 9 |
| | Bio.Reproduction | 7 |
| | Bio.Nutrition | 8 |
| | Bio.Biome | 9 |
| | Bio.Season | 7 |
| | Bio.Population | 7 |
| | Bio.Soil | 8 |
| | Bio.BodyPlan | 9 |
| **Subtotal** | | **76** |
| UWEnergyTags.h | Energy.Type | 12 |
| | Energy.Role | 8 |
| | Energy.State | 9 |
| | Energy.Connection | 5 |
| | Energy.Capacity | 6 |
| **Subtotal** | | **40** |
| UWSpatialTags.h | Spatial.Shape | 9 |
| | Spatial.Volume | 5 |
| | Spatial.Orientation | 5 |
| | Spatial.Symmetry | 3 |
| | Spatial.Connectivity | 7 |
| | Spatial.Scale | 7 |
| **Subtotal** | | **36** |
| UWConstructionTags.h | Construction.Role | 9 |
| | Construction.Snap | 6 |
| | Construction.Integrity | 6 |
| | Construction.Requirement | 7 |
| | Construction.Mode | 7 |
| **Subtotal** | | **35** |
| UWCameraTags.h | Camera.Mode | 13 |
| | Camera.PostProcess | 11 |
| | Camera.LOD | 6 |
| **Subtotal** | | **30** |
| UWAnimationTags.h | Anim.Montage | 18 |
| | Anim.Transition | 9 |
| | Anim.IK | 7 |
| | Anim.Layer | 7 |
| **Subtotal** | | **41** |
| UWVFXTags.h | VFX.Particle | 19 |
| | VFX.Decal | 12 |
| | VFX.Screen | 10 |
| | VFX.Environment | 9 |
| **Subtotal** | | **50** |
| UWPersistenceTags.h | Persistence.Scope | 5 |
| | Persistence.Priority | 5 |
| | Persistence.Serialization | 5 |
| | Persistence.Lifecycle | 5 |
| **Subtotal** | | **20** |
| UWTutorialTags.h | Tutorial.Phase | 11 |
| | Tutorial.Hint | 7 |
| | Tutorial.State | 5 |
| **Subtotal** | | **23** |
| UWCraftingTags.h | Crafting.Station | 12 |
| | Crafting.Process | 12 |
| | Crafting.Quality | 7 |
| | Crafting.Tier | 5 |
| **Subtotal** | | **36** |
| UWTimeTags.h | Time.Duration | 7 |
| | Time.Frequency | 6 |
| | Time.Schedule | 10 |
| | Time.Trigger | 8 |
| **Subtotal** | | **31** |
| UWLogicTags.h | Logic.Gate | 15 |
| | Logic.Signal | 6 |
| | Logic.Condition | 16 |
| | Logic.Trigger | 11 |
| | Logic.Flow | 10 |
| **Subtotal** | | **58** |
| UWInformationTags.h | Info.Medium | 11 |
| | Info.Language | 9 |
| | Info.Domain | 12 |
| | Info.Access | 8 |
| | Info.Reliability | 7 |
| **Subtotal** | | **47** |
| UWProcGenTags.h | ProcGen.Method | 12 |
| | ProcGen.Constraint | 11 |
| | ProcGen.Scope | 13 |
| | ProcGen.Phase | 8 |
| | ProcGen.Quality | 4 |
| | ProcGen.Seed | 5 |
| | ProcGen.Distribution | 8 |
| **Subtotal** | | **61** |
| UWSocialTags.h | Social.Value | 20 |
| | Social.Facet | 20 |
| | Social.Opinion | 12 |
| | Social.OpinionSource | 14 |
| | Social.Status | 12 |
| **Subtotal** | | **78** |
| | | |
| **GRAND TOTAL** | | **~2,933** |

---

## Cross-References

### Which tags does each system read?

| System | Reads These Tag Domains |
|--------|------------------------|
| **AI Tier 0 (Perception)** | Property.*, Taxonomy.Category.*, AI.Perception.*, Zone.*, Affordance.* |
| **AI Tier 1 (Reactive)** | State.Movement.*, State.Combat.*, Action.*, Audio.Surface.* |
| **AI Tier 2 (Tactical)** | Action.*, AI.AlertState.*, AI.Behavior.*, Brain.*, Property.*, Affordance.Satisfy.*, Need.* |
| **AI Tier 3 (Strategic)** | Strategy.*, Goal.*, AI.Personality.*, AI.Emotion.*, AI.Disposition.*, Need.*, Social.Relationship.* |
| **AI Tier 4 (Reflective)** | AI.Memory.*, AI.Personality.*, AI.Emotion.*, Need.* |
| **Combat Module** | Damage.*, Property.Combat.*, Ability.*, Effect.*, Attribute.*, Signal.Combat.* |
| **Inventory Module** | Property.Inventory.*, Slot.*, Taxonomy.Rarity.*, Signal.Inventory.* |
| **Scoring Module** | Score.*, Context.*, Signal.Scoring.*, Zone.ControlPoint.* |
| **Quest Module** | Quest.*, Signal.Quest.*, AI.Role.* |
| **Economy Module** | Property.Economy.*, Signal.Economy.*, Faction.*, Reputation.*, Social.Ownership.* |
| **Environment Module** | Environment.*, Property.Environment.*, Signal.Environment.*, Audio.Reverb.* |
| **Auto-Tagging Pipeline** | Taxonomy.*, Property.*, Preset.*, Affordance.* |
| **Module System** | Module.*, Genre.*, GameMode.*, Property.* |
| **Audio System** | Audio.Surface.*, Audio.Reverb.*, Audio.Category.*, Taxonomy.Material.*, Physics.Acoustic.* |
| **Network/Replication** | Net.Priority.*, Net.Relevancy.*, Net.Authority.*, Net.Dormancy.* |
| **Physics Simulation** | Physics.*, Reaction.*, Property.Physical.*, Taxonomy.Material.* |
| **Ecology/Growth** | Bio.*, Environment.Season.*, Environment.Biome.*, Taxonomy.Category.Natural.* |
| **Power Grid** | Energy.*, Signal.Environment.*, Property.Environment.* |
| **Construction** | Construction.*, Spatial.*, Taxonomy.Category.Structure.*, Taxonomy.Material.* |
| **Crafting System** | Crafting.*, Property.Inventory.*, Taxonomy.Category.Resource.*, Signal.Inventory.ItemCrafted |
| **Camera/View** | Camera.*, State.Character.*, VFX.Screen.* |
| **Animation System** | Anim.*, State.Movement.*, State.Combat.* |
| **VFX System** | VFX.*, Environment.Weather.*, Category.Effect.* |
| **Persistence/Save** | Persistence.*, Net.Priority.* |
| **Tutorial** | Tutorial.*, Quest.Type.Tutorial |
| **Time/Scheduling** | Time.*, Environment.TimeOfDay.*, Environment.Season.*, AI.Behavior.* |
| **Logic/Wiring** | Logic.Gate.*, Logic.Signal.*, Logic.Condition.*, Logic.Trigger.*, Logic.Flow.*, Energy.* |
| **Information/Lore** | Info.Medium.*, Info.Language.*, Info.Domain.*, Info.Access.*, Info.Reliability.*, AI.Memory.* |
| **ProcGen Pipeline** | ProcGen.*, Environment.Biome.*, Taxonomy.Category.*, Spatial.*, Zone.* |
| **Social Simulation** | Social.Value.*, Social.Facet.*, Social.Opinion.*, Social.Status.*, AI.Personality.*, AI.Emotion.*, Faction.*, Reputation.* |
| **Platform/Store** | Accessibility.*, ContentRating.*, UGC.*, Genre.* |

### Which tags does each system write/emit?

| System | Emits These Tags |
|--------|-----------------|
| **AI NPC** | Signal.AI.*, AI.AlertState.* (on self), AI.Emotion.* (on self), Need.* (on self) |
| **Combat** | Signal.Combat.*, State.Combat.* (on actors), Score.* |
| **Inventory** | Signal.Inventory.* |
| **Scoring** | Signal.Scoring.* |
| **Quest** | Signal.Quest.*, Quest.Status.* |
| **Match** | Signal.Match.*, State.Match.* |
| **Environment** | Signal.Environment.*, Environment.Weather.*, Environment.TimeOfDay.* |
| **Social** | Signal.Social.*, Social.Relationship.* |
| **Progression** | Signal.Progression.* |
| **Vehicle** | Signal.Vehicle.* |
| **Building** | Signal.Building.* |
| **Survival** | Signal.Survival.*, Need.Physiological.* |
| **Physics Sim** | Reaction.* (applied to objects during interactions), Physics.* (intrinsic, rarely changes) |
| **Ecology** | Bio.Growth.* (lifecycle transitions), Bio.Season.* (seasonal state changes) |
| **Power Grid** | Energy.State.* (on power actors), Signal.Environment.* |
| **Construction** | Construction.Integrity.* (on structures), Signal.Building.* |
| **Crafting** | Crafting.Quality.* (on crafted items), Signal.Inventory.ItemCrafted |
| **Logic/Wiring** | Logic.Signal.* (on connected actors), Logic.Trigger.* (event emission) |
| **Information** | Info.Access.Discovered (when NPC reads/learns), Info.Reliability.* (when verified) |
| **ProcGen** | ProcGen.Phase.* (pipeline progress), ProcGen.Quality.* (on generated chunks) |
| **Social Sim** | Social.Opinion.* (on NPC pairs), Social.Status.* (on NPCs), Social.OpinionSource.* (event tags) |
| **Camera** | Camera.Mode.* (on player controller), Camera.PostProcess.* |
| **Tutorial** | Tutorial.State.* (on tutorial manager), Tutorial.Phase.* |
| **Persistence** | Persistence.Lifecycle.* (on saved objects) |
| **Time** | Time.Schedule.* (on NPCs), Time.Trigger.* (on timed events) |

---

## Extension Guidelines

1. **Adding new tags:** Add to the appropriate file section. Maintain alphabetical order within sections. Use the most specific parent hierarchy.
2. **Creator-defined tags:** Creators can define custom tags at runtime via config or DataAssets. Use the `UW.Custom.*` namespace prefix.
3. **Genre-specific tags:** When a genre template needs tags not in this taxonomy, add them to the appropriate domain file, NOT a genre-specific file.
4. **Tag deprecation:** Do not remove tags. Mark with `// DEPRECATED: use UW.New.Tag instead` and add a redirect in `UWTagRedirects.ini`.
5. **Naming rules:**
   - PascalCase for each segment: `UW.Action.Combat.TakeCover`
   - No abbreviations except established ones (AI, HP, XP, UI, FX)
   - Hierarchy depth: prefer 3-4 segments, max 5
   - Leaf nodes should be specific enough to be unambiguous

---

## AI Reasoning Chain

The core NPC decision-making path uses three tag domains in sequence:

```
Need (high urgency)  →  Affordance.Satisfy.*  →  Matching Object
─────────────────       ──────────────────       ─────────────────
NPC has                 Search for objects       Find objects with
Need.Physiological      with Affordance          Category.Consumable
.Hunger = 0.9           .Satisfy.Hunger          .Food.Cooked + nearby
```

**Example flow:**
1. NPC's `Need.Physiological.Hunger` is 0.9 (critical)
2. Tier 2 Tactical queries: "which nearby objects have `Affordance.Satisfy.Hunger`?"
3. Finds: Apple (Affordance.Satisfy.Hunger + Category.Consumable.Food.Fruit)
4. Scores action: `Action.Self.Eat` on Apple → score 0.85
5. Selects action → Tier 1 executes: navigate to apple, pick up, eat

**Why three axes matter:**
- `Taxonomy.Category.*` = what it IS (identity)
- `Property.*` = what qualities it HAS (intrinsic)
- `Affordance.*` = what agents CAN DO with it (relational)

A table is `Category.Furniture.Table` + `Property.Physical.Heavy` + `Affordance.Traverse.SitOn` + `Affordance.Provide.Cover` + `Affordance.Grasp.Push`. An NPC that needs cover in combat finds the table via `Affordance.Provide.Cover`. An NPC that needs to eat finds a table via `Affordance.Traverse.SitOn` (to sit and eat at). Same object, different affordances queried by different needs.

---

## Genre Extension Examples

Each Genre Feature Plugin (GFP) adds leaf tags under the established branches. Core taxonomy defines the structure; GFPs add domain-specific leaves.

### Racing GFP
```
UW.Racing.Track.Circuit
UW.Racing.Track.Sprint
UW.Racing.Track.Rally
UW.Racing.Surface.Asphalt
UW.Racing.Surface.Dirt
UW.Racing.Surface.Gravel
UW.Racing.Vehicle.Class.D
UW.Racing.Vehicle.Class.C
UW.Racing.Vehicle.Class.B
UW.Racing.Vehicle.Class.A
UW.Racing.Vehicle.Class.S
UW.Racing.Condition.DRS
UW.Racing.Condition.Pit
UW.Racing.Condition.Caution
UW.Racing.Condition.FinalLap
```

### Horror GFP
```
UW.Horror.ThreatLevel.Safe
UW.Horror.ThreatLevel.Uneasy
UW.Horror.ThreatLevel.Danger
UW.Horror.ThreatLevel.Extreme
UW.Horror.Atmosphere.Calm
UW.Horror.Atmosphere.Tense
UW.Horror.Atmosphere.Dread
UW.Horror.Atmosphere.Panic
UW.Horror.Trigger.JumpScare
UW.Horror.Trigger.SlowReveal
UW.Horror.Trigger.Environmental
UW.Horror.Trigger.Psychological
```

### Puzzle GFP
```
UW.Puzzle.State.Unsolved
UW.Puzzle.State.PartialSolved
UW.Puzzle.State.Solved
UW.Puzzle.State.Failed
UW.Puzzle.Constraint.Spatial
UW.Puzzle.Constraint.Temporal
UW.Puzzle.Constraint.Logic
UW.Puzzle.Constraint.Sequence
UW.Puzzle.Constraint.Pattern
UW.Puzzle.Constraint.Physics
UW.Puzzle.Element.Switch
UW.Puzzle.Element.Key
UW.Puzzle.Element.Lock
UW.Puzzle.Element.Mirror
UW.Puzzle.Element.Pressure
UW.Puzzle.Element.Symbol
```

### Music/Rhythm GFP
```
UW.Music.Beat.OnBeat
UW.Music.Beat.OffBeat
UW.Music.Beat.Syncopated
UW.Music.Tempo.Slow
UW.Music.Tempo.Medium
UW.Music.Tempo.Fast
UW.Music.Difficulty.Easy
UW.Music.Difficulty.Normal
UW.Music.Difficulty.Hard
UW.Music.Difficulty.Expert
UW.Music.Judgment.Perfect
UW.Music.Judgment.Great
UW.Music.Judgment.Good
UW.Music.Judgment.Miss
```

### City Builder GFP
```
UW.CityBuilder.Zone.Residential
UW.CityBuilder.Zone.Commercial
UW.CityBuilder.Zone.Industrial
UW.CityBuilder.Resource.Power
UW.CityBuilder.Resource.Water
UW.CityBuilder.Resource.Waste
UW.CityBuilder.Demand.Low
UW.CityBuilder.Demand.Medium
UW.CityBuilder.Demand.High
UW.CityBuilder.Happiness.Satisfied
UW.CityBuilder.Happiness.Dissatisfied
UW.CityBuilder.Happiness.Protesting
```

---

## Sources

Taxonomy informed by research across:
- SOMA robotics ontology (affordance theory, object dispositions)
- Gibson's ecological affordance theory
- Skyrim Object Categorization Framework (500+ keywords)
- Minecraft tag system (behavioral/identity separation)
- RimWorld def system (simulation depth, ecology, growth cycles)
- The Sims tuning system (social/need modeling, NPC scheduling)
- UE Lyra sample project (GAS tag patterns)
- Microsoft/ESA Accessibility Feature Tags v2.0.1
- ESRB/PEGI/IARC content rating standards
- Game AI Pro utility theory chapters
- Noita / Tears of the Kingdom (material reaction systems, emergent physics)
- Dwarf Fortress (ecological simulation, organism lifecycle, material properties)
- Factorio / Satisfactory / Oxygen Not Included (power grids, energy systems, fluid dynamics)
- Valheim / Rust / Medieval Engineers (construction systems, structural integrity)
- Space Engineers (structural engineering, power networks, component damage)
- PBR material workflow (metallic/roughness/opacity rendering classification)
- Real-world physics simulation: density, friction, thermal conductivity, electrical properties
- Maslow's hierarchy of needs (NPC need modeling)
- Dwarf Fortress personality model (50 facets, 33 values, opinion tracking)
- Crusader Kings 3 (social dynamics, opinion modifiers, personality traits)
- Minecraft Redstone / Factorio circuit network (logic gate wiring, conditional activation)
- Wave Function Collapse, Perlin noise, Voronoi — procedural generation literature
- OCEAN/Big Five personality model (facet-level behavioral tendencies)
