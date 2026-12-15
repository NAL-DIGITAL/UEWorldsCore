# UEWorlds Tag Taxonomy — Compact Reference

> **Compact reference — see TAG_TAXONOMY.md for canonical full-path version**
>
> All tags use the `UW.` prefix. Convention: `extern UEWORLDSCORE_API FNativeGameplayTag` in namespace `UWTags`.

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
| 24 | `UWPhysicsTags.h` | Physics simulation properties | ~106 |
| 25 | `UWReactionTags.h` | Material interactions/reactions | ~58 |
| 26 | `UWBiologicalTags.h` | Biological/ecological systems | ~76 |
| 27 | `UWEnergyTags.h` | Energy/power systems | ~40 |
| 28 | `UWSpatialTags.h` | Spatial/geometric classification | ~36 |
| 29 | `UWConstructionTags.h` | Construction/structural engineering | ~35 |
| 30 | `UWCameraTags.h` | Camera/view/rendering | ~30 |
| 31 | `UWAnimationTags.h` | Animation state classification | ~41 |
| 32 | `UWVFXTags.h` | Visual effects classification | ~50 |
| 33 | `UWPersistenceTags.h` | Save/persistence | ~20 |
| 34 | `UWTutorialTags.h` | Tutorial/onboarding | ~23 |
| 35 | `UWCraftingTags.h` | Crafting/recipe system | ~36 |
| 36 | `UWTimeTags.h` | Temporal/duration/scheduling classification | ~31 |
| 37 | `UWLogicTags.h` | Logic gates, conditions, triggers, flow control | ~58 |
| 38 | `UWInformationTags.h` | Information carriers, languages, knowledge domains | ~47 |
| 39 | `UWProcGenTags.h` | Procedural generation methods, constraints, scope | ~61 |
| 40 | `UWSocialTags.h` | Deep social simulation: values, personality, opinions | ~78 |
| **Total** | | | **~2,933** |

---

## 1. UWGameplayTags.h — Core Gameplay

**Path:** `Public/Core/UWGameplayTags.h`

### State.Character

```
UW.State.Character
  Alive | Dying | Dead | Respawning | Spawning | Spectating | Incapacitated | Unconscious | Invulnerable | Intangible
```

### State.Movement

```
UW.State.Movement
  Idle | Walking | Running | Sprinting | Crouching | Prone | Jumping | Falling | Flying | Swimming
  Climbing | Sliding | Dodging | Dashing | Mounted | Grappling | WallRunning | Gliding | Teleporting | Ragdoll
```

### State.Combat

```
UW.State.Combat
  InCombat | OutOfCombat | Attacking | Blocking | Parrying | Aiming | Reloading
  Stunned | Rooted | Silenced | Disarmed | Feared | Charmed | Taunted | Knocked
  Bleeding | Burning | Poisoned | Frozen | Shielded | Stealthed | Enraged | Exhausted
```

### State.Primitive

```
UW.State.Primitive
  Inactive | Active | Disabled | Locked | Unlocked | Open | Closed
  Broken | Occupied | Depleted | Charging | Charged | Triggered | Cooldown
```

### State.Match

```
UW.State.Match
  WarmUp | Countdown | InProgress | Overtime | HalfTime | Paused | PostMatch | Ended | Abandoned
```

### State.World

```
UW.State.World
  Day | Night | Dawn | Dusk | Storm | Calm | Eclipse | BloodMoon
  Earthquake | Flooding | PowerOutage | Lockdown | Heatwave | Blizzard | VolcanicEruption | Plague
```

### State.UI

```
UW.State.UI
  InGame | Menu | Inventory | Map | Dialog | Shop | Crafting | ScoreBoard | Settings | Cutscene | Loading
```

### Score

```
UW.Score
  Kill | Assist | Death | Suicide | Teamkill | Headshot | MultiKill | KillStreak | FirstBlood
  ObjectiveCapture | ObjectiveDefend | FlagCapture | FlagReturn | Objective | Custom
  Domination | Revenge | Savior | Shutdown | Comeback | Ace | ClutchWin | LongestKillStreak
```

### Context.Kill

```
UW.Context.Kill
  Headshot | Teamkill | FirstBlood | Revenge | Backstab | MidAir | Melee | Explosive
  Environmental | LongRange | NoScope | Collateral | Wallbang | WhileBlind | FinalBlow | Execution
```

### Slot

```
UW.Slot
  MainHand | OffHand | TwoHanded | Head | Face | Neck | Shoulders | Chest | Back
  Arms | Hands | Waist | Legs | Feet | Ring1 | Ring2 | Accessory1 | Accessory2
  Ammo | Mount | Companion
UW.Slot.Cosmetic
  Hat | Cape | Emote | Trail
```

### Damage

```
UW.Damage
  Fire | Ice | Lightning | Poison | Bleed | Holy | Dark | Arcane | Nature | Psychic | Sonic
  Fall | Drowning | Suffocation | Radiation | Explosive | Energy | True
UW.Damage.Physical
  Slash | Pierce | Blunt
UW.Damage.Environment
  Lava | Spike | Crush | Void
```

### Modifier.Op

```
UW.Modifier.Op
  Additive | Multiplicative | Override | Divisive | Maximum | Minimum
```

### Modifier.Source

```
UW.Modifier.Source
  Ability | Item | Buff | Environment | Passive | Aura
```

### Team

```
UW.Team
  None | Spectator | Team1 | Team2 | Team3 | Team4 | FFA | Neutral | Hostile | Friendly
```

### Input.Action

```
UW.Input.Action
  Move | Look | Jump | Crouch | Sprint | Interact | PrimaryFire | SecondaryFire | Reload | Aim
  Ability1 | Ability2 | Ability3 | Ability4 | Ultimate | UseItem | DropItem
  ToggleMap | ToggleInventory | Emote | Ping | Chat
```

---

## 2. UWTaxonomyTags.h — Object Classification

**Path:** `Public/Taxonomy/UWTaxonomyTags.h`

### Category.Natural

```
UW.Taxonomy.Category.Natural.Vegetation
  Tree | Bush | Flower | Grass | Vine | Mushroom | Moss | Crop | Seaweed | DeadTree
UW.Taxonomy.Category.Natural.Rock
  Boulder | Cliff | Pebble | Stalagmite | Crystal | Ore
UW.Taxonomy.Category.Natural.Water
  Pond | River | Lake | Waterfall | Spring | Well | Ocean
UW.Taxonomy.Category.Natural.Terrain
  Ground | Hill | Cave | Cliff | Sand | Snow | Mud | Lava
```

### Category.Structure

```
UW.Taxonomy.Category.Structure
  Wall | Floor | Ceiling | Pillar | Stairs | Door | Window | Fence | Bridge | Arch
  Roof | Gate | Tower | Ramp | Ladder | Balcony | Chimney | Drain | Elevator | Platform
```

### Category.Furniture

```
UW.Taxonomy.Category.Furniture
  Chair | Table | Bed | Shelf | Cabinet | Chest | Bench | Desk | Throne
  Wardrobe | Mirror | Rug | Curtain | Counter | Stool | Hammock | Altar
```

### Category.Prop

```
UW.Taxonomy.Category.Prop
  Container | Barrel | Crate | Pot | Weapon | Tool | Food | Book | Candle | Lantern
  Sign | Flag | Banner | Statue | Painting | Trophy | Clock | Globe | Map | Rope
  Chain | Bag | Sack | Urn | Coin | Key | Scroll | Potion | Gem | Skull | Instrument | Toy
```

### Category.Mechanical

```
UW.Taxonomy.Category.Mechanical
  Lever | Button | Wheel | Gear | Pipe | Valve | Piston | Pulley
  Conveyor | Trap | Turret | Dispenser | Terminal | Switch | PressurePlate
```

### Category.Lighting

```
UW.Taxonomy.Category.Lighting
  Lamp | Torch | Chandelier | Fireplace | Campfire | Brazier | Sconce | Streetlight | Spotlight | Neon | Candelabra
```

### Category.Vehicle

```
UW.Taxonomy.Category.Vehicle
  Cart | Boat | Wagon | Ship | Raft | Car | Truck | Motorcycle | Tank
  Helicopter | Aircraft | Spaceship | Mech | Horse | Bicycle | Train
```

### Category.Creature

```
UW.Taxonomy.Category.Creature
  Humanoid | Robot | Alien
UW.Taxonomy.Category.Creature.Animal
  Domestic | Wild | Bird | Fish | Insect
UW.Taxonomy.Category.Creature.Monster
  Undead | Beast | Demon | Dragon | Elemental | Golem | Spirit
```

### Category.Weapon

```
UW.Taxonomy.Category.Weapon
  Sword | Axe | Mace | Hammer | Spear | Dagger | Staff | Bow | Crossbow | Wand | Shield
  Pistol | Rifle | Shotgun | SMG | Sniper | RocketLauncher | Grenade | Mine | Turret | Flamethrower | Whip
```

### Category.Clothing

```
UW.Taxonomy.Category.Clothing
  Helmet | Hat | Mask | Chestplate | Robe | Shirt | Gloves | Gauntlets | Pants
  Leggings | Boots | Sandals | Cape | Belt | Ring | Amulet | Crown | Backpack
```

### Category.Consumable

```
UW.Taxonomy.Category.Consumable.Food
  Fruit | Meat | Bread | Cooked | Raw
UW.Taxonomy.Category.Consumable.Drink
  Water | Ale | Potion
UW.Taxonomy.Category.Consumable
  Medicine | Poison | Scroll | Grenade | Ammo
```

### Category.Resource

```
UW.Taxonomy.Category.Resource
  Wood | Stone | Fabric | Leather | Crystal | Herb | Bone | Fuel | Electronics
UW.Taxonomy.Category.Resource.Metal
  Iron | Gold | Silver | Copper
```

### Category.Effect

```
UW.Taxonomy.Category.Effect
  Particle | Decal | Fog | Smoke | Fire | Water | Magic | Explosion | Weather | Audio
```

### Taxonomy.Material

```
UW.Taxonomy.Material
  Wood | Stone | Metal | Glass | Fabric | Crystal | Bone | Ice | Leather | Ceramic
  Plastic | Rubber | Concrete | Paper | Organic | Liquid | Energy | Composite | Sand | Clay | Wax | Obsidian | Marble
```

### Taxonomy.Function

```
UW.Taxonomy.Function
  Destructible | Interactable | Container | Climbable | Sittable | LightSource | Physics | Hazard
  Pickup | Blocking | Decoration | Switch | Door | Platform | Spawner | Teleporter | Trigger
  Waypoint | CoverPoint | Mountable | Readable | Stackable | Craftable | Lockable | Pushable | Throwable
```

### Taxonomy.Size

```
UW.Taxonomy.Size
  Tiny | Small | Medium | Large | Huge | Colossal
```

### Taxonomy.Style

```
UW.Taxonomy.Style
  Medieval | Fantasy | Modern | SciFi | Steampunk | PostApocalyptic | Horror | Gothic | Industrial
  Asian | Egyptian | Roman | Viking | Tribal | Cyberpunk | Western | Underwater | Alien | Cartoon | Realistic
```

### Taxonomy.Condition

```
UW.Taxonomy.Condition
  Pristine | Good | Worn | Damaged | Ruined | Rusted | Overgrown | Frozen | Burning | Waterlogged
```

### Taxonomy.Rarity

```
UW.Taxonomy.Rarity
  Common | Uncommon | Rare | Epic | Legendary | Mythic | Unique
```

---

## 3. UWPropertyTags.h — Object Behavioral Properties

**Path:** `Public/Taxonomy/UWPropertyTags.h`

### Property.Physical

```
UW.Property.Physical
  Breakable | Holdable | Heavy | Light | Climbable | Movable | Fixed | Floating | Elastic | Fragile
  Durable | Buoyant | Magnetic | Sticky | Slippery | Rigid | Flexible | Compressible | Hollow | Solid | Porous | Waterproof | Airtight
```

### Property.Inventory

```
UW.Property.Inventory
  Pickable | Stackable | Consumable | Equippable | QuestItem | KeyItem | Craftable
  CraftMaterial | Droppable | Tradeable | Unique | Upgradeable | Rechargeable | Perishable
```

### Property.Combat

```
UW.Property.Combat
  Throwable | Explosive | Shield | Ammo | Armor | Trap | Turret | Deployable | AreaDenial
UW.Property.Combat.Weapon
  Melee | Ranged
```

### Property.Economy

```
UW.Property.Economy
  Sellable | Valuable | Cheap | Tradeable | Currency | Rare | Stolen | Contraband
```

### Property.Social

```
UW.Property.Social
  Sittable | Sleepable | Readable | Playable | Decorative | Openable | Lockable
  Container | Drinkable | Musical | Writable | Examinable | Pettable
```

### Property.Environment

```
UW.Property.Environment
  LightSource | HeatSource | ColdSource | WaterSource | Hazardous | Cover | Destructible
  Climbable | Flammable | Conductive | Radioactive | Shelter | Growable | Harvestable
```

### Property.Visual

```
UW.Property.Visual
  Shiny | Glowing | Transparent | Animated | Large | Small | Camouflaged | Colorful | Dark | Pulsing | Emissive
```

### Property.Material

```
UW.Property.Material
  Wood | Metal | Stone | Glass | Ceramic | Fabric | Organic | Plastic | Crystal | Liquid | Leather | Paper | Ice | Energy
```

### Property.Audio

```
UW.Property.Audio
  Loud | Quiet | Ambient | Musical | Alarming | Rhythmic
```

---

## 4. UWSignalTags.h — Signal Bus Events

**Path:** `Public/Core/UWSignalTags.h`

### Signal.Combat

```
UW.Signal.Combat
  Damage | Kill | Death | Heal | Revive | AbilityUsed | AbilityEnded
  ShieldBroken | ShieldActivated | CriticalHit | Blocked | Parried | Dodged | Missed
  WeaponSwapped | ReloadStarted | ReloadComplete | OutOfAmmo | Combo | Finisher
```

### Signal.Inventory

```
UW.Signal.Inventory
  ItemAdded | ItemRemoved | ItemEquipped | ItemUnequipped | ItemUsed | ItemDropped
  ItemCrafted | ItemUpgraded | ItemBroken | ItemRepaired | InventoryFull | LootCollected
```

### Signal.Scoring

```
UW.Signal.Scoring
  ScoreChanged | LeaderChanged | ObjectiveComplete | WinCondition | MilestoneReached | BountyPlaced | BountyClaimed
```

### Signal.Quest

```
UW.Signal.Quest
  QuestStarted | QuestComplete | QuestFailed | QuestAbandoned | ObjectiveProgress | ObjectiveComplete
  QuestDiscovered | QuestUpdated | DialogStarted | DialogChoice | DialogEnded
```

### Signal.Movement

```
UW.Signal.Movement
  ZoneEntered | ZoneLeft | Teleported | Launched | Mounted | Dismounted | Landed
  FallDamage | StaminaDepleted | StaminaRecovered | SpeedChanged | PathBlocked | EnteredWater | ExitedWater
```

### Signal.Interaction

```
UW.Signal.Interaction
  Started | Complete | Cancelled | ChoiceMade | Unlocked | Locked | Examined | Activated | Deactivated
```

### Signal.Environment

```
UW.Signal.Environment
  SwitchToggled | DoorOpened | DoorClosed | DoorLocked | DoorUnlocked | TimerExpired
  SpawnerTriggered | ObjectDestroyed | ObjectSpawned | TrapTriggered | ExplosionOccurred
  WeatherChanged | TimeOfDayChanged | LightToggled | FireStarted | FireExtinguished | FloodStarted | StructureCollapsed
```

### Signal.Social

```
UW.Signal.Social
  ChatMessage | EmotePlayed | TradeStarted | TradeComplete | TradeCancelled
  GroupJoined | GroupLeft | GroupCreated | GroupDisbanded
  FriendAdded | FriendRemoved | VoiceStarted | VoiceStopped | PingSent | GiftSent | Applauded
```

### Signal.AI

```
UW.Signal.AI
  ThreatDetected | ThreatLost | ObjectDiscovered | GoalChanged | BrainSwitched | MemoryFormed
  ActionDecided | StrategyChanged | SLMFallback | SLMResponse | LLMRequest | LLMResponse | LLMFailed
  PatrolCompleted | AlertStateChanged | TargetChanged | MoodChanged | RelationshipChanged
```

### Signal.Match

```
UW.Signal.Match
  MatchCreated | MatchStarted | PhaseChanged | MatchEnded | MatchAbandoned
  PlayerJoined | PlayerLeft | PlayerReady | TeamChanged
  RoundStarted | RoundEnded | OvertimeStarted | SuddenDeath | VoteStarted | VoteEnded
```

### Signal.Economy

```
UW.Signal.Economy
  CurrencyChanged | PurchaseMade | SaleCompleted | TradeComplete
  AuctionStarted | AuctionBid | AuctionEnded | PriceChanged | RewardGranted | TaxCollected
```

### Signal.Progression

```
UW.Signal.Progression
  XPGained | LevelUp | SkillUnlocked | SkillUpgraded | AchievementEarned | AchievementProgress
  TitleEarned | ReputationChanged | RecipeUnlocked | AreaDiscovered | LoreDiscovered
```

### Signal.Vehicle

```
UW.Signal.Vehicle
  Entered | Exited | Destroyed | DamageTaken | FuelDepleted | Repaired | Boosted
```

### Signal.Building

```
UW.Signal.Building
  PlacementStarted | PlacementComplete | Demolished | Upgraded | Repaired | BlueprintUnlocked
```

### Signal.Survival

```
UW.Signal.Survival
  HungerChanged | ThirstChanged | TemperatureChanged | HungerCritical | ThirstCritical
  Hypothermia | Overheating | RestNeeded | Rested | DiseaseContracted | DiseaseCured
```

---

## 5. UWAITags.h — AI NPC Cognition

**Path:** `Public/AI/UWAITags.h`

### Brain

```
UW.Brain
  Combat | Guardian | Social | Explorer | Merchant | Tester | Farmer | Builder | Healer
  Thief | Hunter | Patrol | Companion | Civilian | Boss | Minion | Custom
```

### AI.Emotion

```
UW.AI.Emotion
  Neutral | Happy | Sad | Angry | Afraid | Surprised | Disgusted | Curious | Bored | Excited
  Anxious | Confident | Desperate | Grateful | Jealous | Proud | Ashamed | Suspicious | Amused | Nostalgic
```

### AI.Disposition

```
UW.AI.Disposition
  Friendly | Neutral | Unfriendly | Hostile | Fearful | Adoring | Respectful
  Contemptuous | Indifferent | Cautious | Trusting | Distrusting | Loyal | Treacherous
```

### AI.Role

```
UW.AI.Role
  Merchant | Guard | Innkeeper | Blacksmith | Healer | QuestGiver | Farmer | Noble | Beggar | Thief
  Priest | Scholar | Soldier | Commander | Scout | Bard | Hunter | Fisher | Miner | Alchemist
  Cook | Tailor | Courier | Child | Elder | Boss | Miniboss | Companion | Follower
```

### AI.AlertState

```
UW.AI.AlertState
  Unaware | Relaxed | Suspicious | Alert | Combat | Searching | Fleeing | Panicked
```

### AI.Personality

```
UW.AI.Personality
  Brave | Cowardly | Aggressive | Cautious | Greedy | Generous | Loyal | Selfish | Patient | Impulsive
  Intelligent | Foolish | Honest | Deceptive | Compassionate | Cruel | Curious | Stubborn | Humorous | Serious
```

### AI.Perception

```
UW.AI.Perception.Sight
  Player | Enemy | Ally | Object | Projectile
UW.AI.Perception.Hearing
  Footsteps | Gunshot | Explosion | Voice | Alarm | Ambient
UW.AI.Perception.Touch
  Damage | Proximity
UW.AI.Perception.Smell
  Food | Fire | Blood
```

### AI.Memory

```
UW.AI.Memory.Episode
  Combat | Social | Discovery | Trade | Death | Injury | Help | Betrayal
UW.AI.Memory.Outcome
  Success | Failure | Neutral | Fled | Survived
```

### AI.Behavior

```
UW.AI.Behavior
  Idle | Patrol | Guard | Chase | Flee | Attack | Defend | Search | Investigate | Hide
  Loot | Trade | Craft | Farm | Fish | Mine | Cook | Sleep | Eat | Drink
  Pray | Converse | Wander | Follow | Escort | Retreat | Rally | Ambush | Heal | Repair | Build
```

---

## 6. UWAbilityTags.h — Abilities, Effects & Attributes

**Path:** `Public/Abilities/UWAbilityTags.h`

### Ability

```
UW.Ability.Melee
  Light | Heavy | Combo | Charge | Spin | Thrust | Cleave
UW.Ability.Ranged
  Shot | Burst | Charge | Spread | Beam | Lob
UW.Ability
  Throw | Block | Parry | Dodge | Dash | Jump | DoubleJump | WallJump | Interact | UseItem
  Summon | Teleport | Stealth | Taunt | Ultimate | Passive
UW.Ability.Heal
  Self | Target | Area
UW.Ability.Buff
  Self | Target | Area
UW.Ability.Debuff
  Target | Area
```

### Effect

```
UW.Effect.Damage
  Instant | OverTime
UW.Effect.Heal
  Instant | OverTime
UW.Effect.Buff
  Speed | Damage | Defense | CritChance | AttackSpeed | Regen | Resistance | Lifesteal
UW.Effect.Debuff
  Slow | Weaken | Vulnerable | Blind | Silence | Root | Stun | Fear | Charm | Taunt
  Sleep | Confuse | Curse | Poison | Bleed | Burn | Freeze | Shock
UW.Effect
  Shield | Immunity | Cleanse | Resurrect | Stealth | Reveal
```

### Attribute

```
UW.Attribute
  Health | MaxHealth | Shield | MaxShield | Stamina | MaxStamina | Mana | MaxMana
  BaseDamage | AttackSpeed | CritChance | CritMultiplier | Armor | DamageReduction | BlockEfficiency
  MoveSpeed | JumpHeight | SprintMultiplier | StaminaRegen | ManaRegen | HealthRegen
  Level | Experience | Hunger | Thirst | Temperature | Sanity
  Strength | Dexterity | Intelligence | Charisma | Luck | Perception | Endurance
```

### Cooldown

```
UW.Cooldown
  Global | Melee | Ranged | Ability | Ultimate | Item | Dodge | Heal
```

---

## 7. UWEnvironmentTags.h — World State

**Path:** `Public/Environment/UWEnvironmentTags.h`

### Environment.Weather

```
UW.Environment.Weather
  Clear | Cloudy | Overcast | Fog | Hail | Sandstorm | AcidRain | MagicStorm | AshFall
UW.Environment.Weather.Rain
  Light | Heavy
UW.Environment.Weather.Storm
  Thunder | Hurricane
UW.Environment.Weather.Snow
  Light | Blizzard
UW.Environment.Weather.Wind
  Calm | Breezy | Gale
```

### Environment.TimeOfDay

```
UW.Environment.TimeOfDay
  Dawn | Morning | Midday | Afternoon | Dusk | Evening | Night | Midnight
```

### Environment.Season

```
UW.Environment.Season
  Spring | Summer | Autumn | Winter | Wet | Dry
```

### Environment.Biome

```
UW.Environment.Biome
  Forest | Desert | Tundra | Swamp | Mountain | Plains | Jungle | Savanna | Ocean | Coast
  Underground | Cave | Volcanic | Arctic | Urban | Ruins | Dungeon | Void | Skylands
```

### Environment.Condition

```
UW.Environment.Condition
  SafeZone | DangerZone | PvPEnabled | NoBuild | NoFly | Underwater | LowGravity | HighGravity
  Toxic | Irradiated | Dark | Bright | Windy | Slippery | Muddy | Flooded
```

### Environment.Light

```
UW.Environment.Light
  Bright | Dim | Dark | Pitch | Flickering | Colored
```

---

## 8. UWInteractionTags.h — Interaction Types

**Path:** `Public/Interaction/UWInteractionTags.h`

### Interaction.Type

```
UW.Interaction.Type
  Use | Pickup | Drop | Equip | Unequip | Open | Close | Lock | Unlock | Read | Examine
  Talk | Trade | Sit | Sleep | Cook | Craft | Repair | Build | Demolish | Mine | Chop | Fish
  Harvest | Plant | Water | Feed | Pet | Mount | Dismount | Push | Pull | Rotate | Throw
  Activate | Deactivate | Steal | Loot | Pray | Play | Tune | Fill | Empty
```

### Interaction.Requirement

```
UW.Interaction.Requirement
  Key | Tool | Skill | Level | Quest | Reputation | Item | EmptyHands
  Crouch | Proximity | LineOfSight | NoEnemies | DayOnly | NightOnly
```

---

## 9. UWPresetTags.h — Object Preset Identifiers

**Path:** `Public/Taxonomy/UWPresetTags.h`

### Preset

```
UW.Preset.Furniture
  Chair | Table | Bed | Shelf | Cabinet | Chest | Bench | Desk | Throne | Wardrobe | Door | Bookshelf | Altar | Vase
UW.Preset.Weapon
  Sword | Axe | Mace | Bow | Crossbow | Dagger | Staff | Spear | Shield | Pistol | Rifle | Shotgun | Grenade
UW.Preset.Food
  Apple | Bread | Meat | Potion | Water | Ale
UW.Preset.Container
  Barrel | Crate | Sack | Urn | TreasureChest
UW.Preset.Nature
  Tree | Rock | Bush | Flower
UW.Preset.Light
  Torch | Lantern | Campfire | Chandelier | Candle
UW.Preset.Trap
  Spike | Tripwire | PitFall | PressurePlate
UW.Preset.Vehicle
  Cart | Boat | Horse
UW.Preset.Misc
  Book | Key | Scroll | Coin | Gem | Map | Compass | Rope | Instrument
```

---

## 10. UWModuleTags.h — Gameplay Modules & Genre Templates

**Path:** `Public/Core/UWModuleTags.h`

### Module

```
UW.Module
  Combat | Inventory | Equipment | Scoring | Health | Stamina | Quest | Dialog | Economy
  Crafting | Building | Farming | Fishing | Mining | Cooking | Survival | Stealth | Vehicle
  Pet | Mount | Housing | Weather | DayNight | Reputation | Faction | Racing | Puzzle
  Photography | Music | Parkour | Swimming | Physics | Ecology | Power | Construction
  ProcGen | Logic | Social | Information
```

### Genre

```
UW.Genre.Shooter
  Arena | BattleRoyale | Tactical
UW.Genre.RPG
  Action | Dungeon | OpenWorld
UW.Genre.Survival
  Wilderness | Zombie | Space
UW.Genre.Sandbox
  Creative | Building
UW.Genre.Racing
  Arcade | Simulation
UW.Genre.Horror
  Survival | Psychological
UW.Genre.Platformer
  2D | 3D
UW.Genre.Strategy
  RTS | TowerDefense
UW.Genre.Social
  Hub | Party
UW.Genre.Adventure
  Puzzle | Exploration
UW.Genre.Sports
  Ball | Combat
UW.Genre.Stealth
  Infiltration
UW.Genre.Farming
  Sim
```

---

## 11. UWQuestTags.h — Quest & Progression System

**Path:** `Public/Quest/UWQuestTags.h`

### Quest.Type

```
UW.Quest.Type
  Main | Side | Daily | Weekly | Event | Hidden | Repeatable | Tutorial | Bounty
  Escort | Delivery | Collection | Kill | Exploration | Puzzle | Defense | Rescue | Crafting | Faction
```

### Quest.Objective

```
UW.Quest.Objective
  Kill | Collect | Deliver | Reach | Escort | Defend | Survive | Craft | Talk
  Investigate | Find | Use | Build | Destroy | Capture | Stealth | Race | Solve | Trade | Photo
```

### Quest.Status

```
UW.Quest.Status
  Undiscovered | Available | Active | Complete | Failed | Abandoned | Locked | Expired
```

### Quest.Reward

```
UW.Quest.Reward
  XP | Gold | Item | Equipment | Recipe | Skill | Reputation | Title | Cosmetic | Unlock
```

### Achievement

```
UW.Achievement
  Combat | Exploration | Social | Crafting | Collection | Story | Challenge | Hidden | Seasonal
```

---

## 12. UWNavigationTags.h — Spatial & Navigation

**Path:** `Public/Navigation/UWNavigationTags.h`

### Zone

```
UW.Zone
  Spawn | SafeZone | CombatZone | PvPZone | BossArena | Dungeon | Town | Wilderness
  Underground | Interior | Exterior | CaptureZone | RestrictedArea | DeathZone | TriggerZone
  Checkpoint | Shop | Crafting | Housing
UW.Zone.ControlPoint
  A | B | C
```

### Nav.Point

```
UW.Nav.Point
  Patrol | Guard | Sniper | Cover | Flank | Retreat | Ambush | Rally
  Gather | Rest | LookOut | Entry | Exit | ChokePoint | HighGround | Shortcut
```

### Nav.Link

```
UW.Nav.Link
  Jump | Climb | Swim | Crawl | Vault | Zipline | Ladder | Teleporter | Door | DestructibleWall
```

### Landmark

```
UW.Landmark
  Building | Monument | Bridge | Tower | Gate | Fountain | Market | Temple | Mine | Camp | Ruin | Dock | Farm | Cave
```

---

## 13. UWActionTags.h — NPC/Player Action Classification

**Path:** `Public/AI/UWActionTags.h`

### Action.Combat

```
UW.Action.Combat
  Defend | Block | Dodge | Parry | Flank | Suppress | Retreat | Advance | TakeCover
  ThrowGrenade | SetTrap | Reload | SwapWeapon | UseAbility | HealSelf | HealAlly | Revive
  CallReinforcements | Ambush | Charge | Snipe | Execute
UW.Action.Combat.Attack
  Melee | Ranged | Area
```

### Action.Social

```
UW.Action.Social
  Greet | Talk | Trade | Gift | Barter | Compliment | Insult | Threaten | Persuade | Deceive
  Beg | Dismiss | Follow | Lead | Emote | Wave | Bow | Dance | Laugh | Cry
```

### Action.Movement

```
UW.Action.Movement
  MoveTo | Patrol | Flee | Follow | Wander | Sprint | Sneak | Climb | Swim | Jump
  Teleport | Mount | Dismount | PathfindTo | StopMoving
```

### Action.Interaction

```
UW.Action.Interaction
  PickUp | Drop | Use | Open | Close | Activate | Examine | Loot | Craft | Cook | Build | Repair | Harvest | Mine | Fish
```

### Action.Self

```
UW.Action.Self
  Wait | Rest | Eat | Drink | Sleep | Meditate | Pray | Think | EquipItem | UseItem | ReadBook | PlayInstrument
```

---

## 14. UWStrategyTags.h — Strategic Layer Tags

**Path:** `Public/AI/UWStrategyTags.h`

### Strategy

```
UW.Strategy
  Aggressive | Defensive | Evasive | Stealthy | Supportive | Balanced | Berserker | Sniper
  Flanker | Tank | HitAndRun | Siege | Guerrilla | Diplomatic | Economic | Explorative
```

### Goal

```
UW.Goal.Combat
  EliminateTarget | DefendPosition | CaptureZone | Survive | EscortAlly | RetrieveItem | HoldLine | Ambush | Patrol
UW.Goal.Social
  BuildRelationship | Trade | DeliverMessage | GatherInformation | Entertain | Recruit
UW.Goal.Exploration
  ExploreArea | FindObject | MapTerritory | DiscoverSecret | ScoutAhead
UW.Goal.Survival
  FindFood | FindShelter | FindWater | StayWarm | AvoidDanger
UW.Goal.Economy
  EarnMoney | CollectResources | FulfillOrder | RestockInventory
UW.Goal.Personal
  ReturnHome | Rest | Practice | Worship | Mourn
UW.Goal.Testing
  CoverArea | TestFeature | StressTest | FindBugs | MeasureBalance
```

---

## 15. UWFactionTags.h — Factions & Reputation

**Path:** `Public/Social/UWFactionTags.h`

### Faction

```
UW.Faction
  Player | Neutral | Hostile | Wildlife | Merchant | Guard | Bandit | Undead | Demon
  Custom1 | Custom2 | Custom3
UW.Faction.Guild
  Warrior | Mage | Thief
UW.Faction.Kingdom
  Castle | Village
```

### Reputation

```
UW.Reputation
  Hated | Hostile | Unfriendly | Neutral | Friendly | Honored | Revered | Exalted
```

### Social.Relationship

```
UW.Social.Relationship
  Stranger | Acquaintance | Friend | CloseFriend | Rival | Enemy | Lover | Spouse
  Family | Master | Servant | Mentor | Student | Ally | Vassal | Overlord
```

### Social.Ownership

```
UW.Social.Ownership
  Owned | Unowned | Shared | Stolen | Quest | Public | Contraband
```

---

## 16. UWAffordanceTags.h — Agent-Object Affordances (SOMA-Inspired)

**Path:** `Public/Taxonomy/UWAffordanceTags.h`

### Affordance.Grasp

```
UW.Affordance.Grasp
  Pickup | Carry | Throw | Wield | Push | Pull | Rotate | Stack | Attach | Detach
```

### Affordance.Traverse

```
UW.Affordance.Traverse
  WalkOn | SitOn | LieOn | ClimbOn | HangFrom | SwingFrom | SlideDown | JumpOver
  CrawlUnder | PassThrough | SwimIn | DiveInto | TeleportVia
```

### Affordance.Contain

```
UW.Affordance.Contain
  PutInto | TakeFrom | Fill | Empty | Store
```

### Affordance.Transform

```
UW.Affordance.Transform
  Cut | Break | Crush | Melt | Freeze | Burn | Cook | Brew | Forge | Carve
  Weave | Mix | Combine | Refine | Disassemble | Repair | Upgrade | Enchant
```

### Affordance.Consume

```
UW.Affordance.Consume
  Eat | Drink | Inhale | Read | Fuel | Absorb
```

### Affordance.Activate

```
UW.Affordance.Activate
  Toggle | Press | Pull | Turn | Insert | Unlock | Ignite | Extinguish | Aim | Fire | Reload | Charge
```

### Affordance.Provide

```
UW.Affordance.Provide
  Light | Heat | Shelter | Cover | Concealment | Shade | Power | Sound | Information | Healing | Oxygen
```

### Affordance.Satisfy

```
UW.Affordance.Satisfy
  Hunger | Thirst | Rest | Warmth | Safety | Social | Entertainment | Knowledge | Hygiene | Comfort
```

### Affordance.Social

```
UW.Affordance.Social
  TalkTo | TradeWith | GiveGift | Command | Follow | GatherAround
```

---

## 17. UWNeedTags.h — NPC Needs Hierarchy (Utility AI)

**Path:** `Public/AI/UWNeedTags.h`

### Need.Physiological

```
UW.Need.Physiological
  Hunger | Thirst | Sleep | Warmth | Coolness | Oxygen | Health
```

### Need.Safety

```
UW.Need.Safety
  PhysicalSafety | Shelter | WeaponReady | ArmorReady | Escape | ResourceSecurity
```

### Need.Social

```
UW.Need.Social
  Belonging | Friendship | Romance | FamilyBond | GroupIdentity | Communication
```

### Need.Esteem

```
UW.Need.Esteem
  Respect | Status | Achievement | Mastery | Recognition | Autonomy
```

### Need.Growth

```
UW.Need.Growth
  Creativity | Exploration | Knowledge | Purpose
```

### Need.Drive

```
UW.Need.Drive
  Curiosity | Greed | Revenge | Duty | Loyalty | SelfPreservation | Altruism | Ambition
```

---

## 18. UWAudioTags.h — Audio Classification

**Path:** `Public/Audio/UWAudioTags.h`

### Audio.Surface

```
UW.Audio.Surface
  Concrete | Wood | Metal | Gravel | Sand | Grass | Mud | Water | Snow | Ice | Carpet | Tile | Glass | Dirt | Stone | Flesh
```

### Audio.Reverb

```
UW.Audio.Reverb
  None | SmallRoom | LargeRoom | Hall | Cave | Canyon | Tunnel | Forest | OpenField | Underwater | Cathedral
```

### Audio.Category

```
UW.Audio.Category
  Ambient | Music | SFX | Voice | UI | Foley | Stinger | Cinematic
```

---

## 19. UWNetTags.h — Networking / Replication

**Path:** `Public/Net/UWNetTags.h`

### Net.Priority

```
UW.Net.Priority
  Critical | High | Normal | Low | Background
```

### Net.Relevancy

```
UW.Net.Relevancy
  Always | OwnerOnly | TeamOnly | Proximity | LineOfSight | Never
```

### Net.Authority

```
UW.Net.Authority
  Server | Client | Predicted | Simulated
```

### Net.Dormancy

```
UW.Net.Dormancy
  Awake | Dormant | Initial
```

---

## 20. UWAccessibilityTags.h — Accessibility Features

**Path:** `Public/Platform/UWAccessibilityTags.h`

### Accessibility.Audio

```
UW.Accessibility.Audio
  MultipleVolumeControls | MonoSound | NarratedMenus | AudioDescription | VisualAudioRepresentation
```

### Accessibility.Visual

```
UW.Accessibility.Visual
  Subtitles | ScreenNarration | HighContrast | ColorblindMode | ScreenMagnification | MotionReduction | FlashReduction | LargeText
```

### Accessibility.Input

```
UW.Accessibility.Input
  BasicRemapping | FullRemapping | StickInversion | NoButtonHolds | NoQTEs | OneHandedPlay | TouchAlternatives | AimAssist
```

### Accessibility.Gameplay

```
UW.Accessibility.Gameplay
  DifficultyLevels | SaveAnytime | SkipChallenges | InvincibilityMode | SlowMotion | NavigationAssist
```

---

## 21. UWContentRatingTags.h — Content Classification

**Path:** `Public/Platform/UWContentRatingTags.h`

### ContentRating.Violence

```
UW.ContentRating.Violence
  None | Cartoon | Fantasy | Realistic | Intense | Gore
```

### ContentRating.Language

```
UW.ContentRating.Language
  None | Mild | Strong | CrudeHumor
```

### ContentRating.Sexual

```
UW.ContentRating.Sexual
  None | Suggestive | PartialNudity
```

### ContentRating.Substances

```
UW.ContentRating.Substances
  None | Tobacco | Alcohol | Drugs
```

### ContentRating.Fear

```
UW.ContentRating.Fear
  None | Mild | Intense | Horror
```

### ContentRating.Interactive

```
UW.ContentRating.Interactive
  UsersInteract | InGamePurchases | UserGeneratedContent | UnrestrictedInternet
```

---

## 22. UWGameModeTags.h — Game Mode Configuration

**Path:** `Public/Core/UWGameModeTags.h`

### GameMode.TeamStructure

```
UW.GameMode.TeamStructure
  FFA | Teams | Coop | Solo | Asymmetric
```

### GameMode.WinCondition

```
UW.GameMode.WinCondition
  Score | Elimination | Survival | Objective | Time | Race | Capture | Extraction
  KingOfHill | Payload | BattleRoyale | Domination | CTF
```

### GameMode.Respawn

```
UW.GameMode.Respawn
  None | Instant | Delayed | Wave | Revive | Checkpoint
```

### GameMode.Progression

```
UW.GameMode.Progression
  Linear | OpenWorld | Procedural | Roguelike | Sandbox | Narrative
```

---

## 23. UWUGCTags.h — User-Generated Content Metadata

**Path:** `Public/Platform/UWUGCTags.h`

### UGC.Status

```
UW.UGC.Status
  Draft | Review | Published | Featured | Deprecated | Banned | Archived
```

### UGC.ContentType

```
UW.UGC.ContentType
  World | GameMode | Character | Item | Vehicle | Building | Map | Script | Sound | Music
```

### UGC.PlayerCount

```
UW.UGC.PlayerCount
  Solo | Duo | SmallGroup | LargeGroup | Massive
```

---

## 24. UWPhysicsTags.h — Physics Simulation Properties

**Path:** `Public/Physics/UWPhysicsTags.h`

### Physics.Density

```
UW.Physics.Density
  Gas | Foam | Light | Medium | Heavy | UltraHeavy
```

### Physics.Friction

```
UW.Physics.Friction
  Frictionless | Slick | Low | Normal | High | Grip
```

### Physics.Thermal

```
UW.Physics.Thermal
  Conductor | Insulator | Resistant | MeltLow | MeltMedium | MeltHigh | MeltExtreme
  Fireproof | Cryogenic | HeatSink | HeatSource
```

### Physics.Electrical

```
UW.Physics.Electrical
  Conductor | Insulator | Semiconductor | Superconductor | Grounded | Charged | Static
```

### Physics.Optical

```
UW.Physics.Optical
  Opaque | Translucent | Transparent | Reflective | Refractive | Luminescent
  Phosphorescent | Fluorescent | UVReactive | Iridescent | Absorptive
```

### Physics.Acoustic

```
UW.Physics.Acoustic
  Resonant | Dampening | Reflective | Absorptive | Amplifying | Insulating
```

### Physics.Fluid

```
UW.Physics.Fluid
  Viscous | Thin | Gaseous | Permeable | Impermeable | Absorbent
  Hydrophobic | Hydrophilic | Volatile | Soluble | Immiscible
```

### Physics.Structural

```
UW.Physics.Structural
  Rigid | Flexible | Brittle | Ductile | Tensile | Compressive | ShearResistant | Elastic | Plastic
```

### Physics.Surface

```
UW.Physics.Surface
  Smooth | Rough | Polished | Matte | Grooved | Pitted | Corrugated | Granular
```

### Physics.Buoyancy

```
UW.Physics.Buoyancy
  Sinks | Neutrally | Floats | Hovers
```

### Physics.Magnetism

```
UW.Physics.Magnetism
  Ferromagnetic | Diamagnetic | Paramagnetic | Nonmagnetic
```

### Physics.Radioactivity

```
UW.Physics.Radioactivity
  None | Low | Medium | High | Extreme
```

### Physics.Restitution

```
UW.Physics.Restitution
  Inelastic | Low | Normal | High | SuperElastic
```

### Physics.Aerodynamics

```
UW.Physics.Aerodynamics
  Streamlined | Bluff | Flat | Sail | Tumbling | Negligible
```

### Physics.StressResponse

```
UW.Physics.StressResponse
  Shatters | Crumbles | Bends | Tears | Splinters | Deforms | Withstands
```

---

## 25. UWReactionTags.h — Material Interactions & Reactions

**Path:** `Public/Physics/UWReactionTags.h`

### Reaction.Combustion

```
UW.Reaction.Combustion
  Flammable | Inflammable | SelfIgniting | Fireproof | FireRetardant | Explosive | Smoldering
```

### Reaction.Corrosion

```
UW.Reaction.Corrosion
  Rustable | AcidVulnerable | AcidResistant | Oxidizable | Tarnishable | Rotting | Inert
```

### Reaction.PhaseChange

```
UW.Reaction.PhaseChange
  Meltable | Freezable | Evaporable | Condensable | Sublimatable | Solidifiable
```

### Reaction.Chemical

```
UW.Reaction.Chemical
  Acidic | Alkaline | Neutral | Reactive | Catalyst | Toxic | Solvent | Precipitant
```

### Reaction.Weathering

```
UW.Reaction.Weathering
  WindErosion | WaterErosion | FreezeThaw | UVDegradation | SaltDamage | MossGrowth | Staining
```

### Reaction.Electrical

```
UW.Reaction.Electrical
  Conducts | Arcs | Shorts | Grounds | Melts | Ignites
```

### Reaction.Water

```
UW.Reaction.Water
  Dissolves | Absorbs | Repels | Corrodes | Swells | Weakens | Conducts | Extinguishes
```

### Reaction.Degradation

```
UW.Reaction.Degradation
  Rusting | Rotting | Crumbling | Fading | Warping | Peeling | Tarnishing | Splintering | Pitting
```

---

## 26. UWBiologicalTags.h — Biological & Ecological Systems

**Path:** `Public/Ecology/UWBiologicalTags.h`

### Bio.Growth

```
UW.Bio.Growth
  Seed | Sprout | Sapling | Juvenile | Mature | Flowering | Fruiting | Aging | Dying | Dead | Decaying | Fossilized
```

### Bio.Ecosystem

```
UW.Bio.Ecosystem
  Producer | PrimaryConsumer | SecondaryConsumer | ApexPredator | Decomposer | Pollinator | Symbiont | Parasite | Scavenger
```

### Bio.Reproduction

```
UW.Bio.Reproduction
  Seeds | Spores | Eggs | LiveBirth | Budding | Cloning | Pollination
```

### Bio.Nutrition

```
UW.Bio.Nutrition
  Edible | Inedible | Poisonous | Medicinal | Hallucinogenic | Nutritious | Empty | Spoiled
```

### Bio.Biome

```
UW.Bio.Biome
  Tropical | Temperate | Arid | Arctic | Aquatic | Subterranean | Volcanic | Swamp | Coastal
```

### Bio.Season

```
UW.Bio.Season
  YearRound | SpringBloom | SummerPeak | AutumnHarvest | WinterDormant | Migratory | Hibernating
```

### Bio.Population

```
UW.Bio.Population
  Thriving | Stable | Declining | Endangered | Extinct | Invasive | Overpopulated
```

### Bio.Soil

```
UW.Bio.Soil
  Fertile | Barren | Rocky | Sandy | Muddy | Frozen | Contaminated | Enriched
```

### Bio.BodyPlan

```
UW.Bio.BodyPlan
  Biped | Quadruped | Serpentine | Avian | Aquatic | Insectoid | Amorphous | Arboreal | Burrowing
```

---

## 27. UWEnergyTags.h — Energy & Power Systems

**Path:** `Public/Systems/UWEnergyTags.h`

### Energy.Type

```
UW.Energy.Type
  Electrical | Thermal | Kinetic | Potential | Chemical | Nuclear | Solar | Wind | Hydro | Geothermal | Magical | Mechanical
```

### Energy.Role

```
UW.Energy.Role
  Generator | Consumer | Storage | Transformer | Conduit | Switch | Regulator | Relay
```

### Energy.State

```
UW.Energy.State
  Generating | Consuming | Storing | Transmitting | Idle | Overloaded | Depleted | Charging | Discharging
```

### Energy.Connection

```
UW.Energy.Connection
  Wired | Wireless | Piped | Adjacent | Broadcast
```

### Energy.Capacity

```
UW.Energy.Capacity
  Tiny | Small | Medium | Large | Massive | Infinite
```

---

## 28. UWSpatialTags.h — Spatial & Geometric Classification

**Path:** `Public/Spatial/UWSpatialTags.h`

### Spatial.Shape

```
UW.Spatial.Shape
  Flat | Curved | Pointed | Spherical | Cylindrical | Cubic | Pyramidal | Irregular | Conical
```

### Spatial.Volume

```
UW.Spatial.Volume
  Solid | Hollow | Perforated | Skeletal | Portal
```

### Spatial.Orientation

```
UW.Spatial.Orientation
  Vertical | Horizontal | Diagonal | Inverted | FreeForm
```

### Spatial.Symmetry

```
UW.Spatial.Symmetry
  Bilateral | Radial | Asymmetric
```

### Spatial.Connectivity

```
UW.Spatial.Connectivity
  Standalone | Connected | Networked | Stackable | Nested | Tiled | Modular
```

### Spatial.Scale

```
UW.Spatial.Scale
  Microscopic | Handheld | Furniture | Room | Building | District | Landscape
```

---

## 29. UWConstructionTags.h — Construction & Structural Engineering

**Path:** `Public/Construction/UWConstructionTags.h`

### Construction.Role

```
UW.Construction.Role
  Foundation | Support | Span | LoadBearing | Decorative | Enclosure | Partition | Roofing | Flooring
```

### Construction.Snap

```
UW.Construction.Snap
  Grid | Edge | Corner | Center | Socket | FreePlace
```

### Construction.Integrity

```
UW.Construction.Integrity
  Fragile | Weak | Normal | Strong | Reinforced | Indestructible
```

### Construction.Requirement

```
UW.Construction.Requirement
  Foundation | Support | Adjacent | Grounded | Covered | Powered | Workbench
```

### Construction.Mode

```
UW.Construction.Mode
  Placement | Rotation | Scaling | Painting | Demolition | Blueprint | Copy
```

---

## 30. UWCameraTags.h — Camera, View & Rendering

**Path:** `Public/Camera/UWCameraTags.h`

### Camera.Mode

```
UW.Camera.Mode
  FirstPerson | ThirdPerson | ThirdPersonClose | TopDown | Isometric | SideScroll
  Cinematic | FreeCam | Orbital | SecurityCam | DeathCam | SpectatorFree | SpectatorFollow
```

### Camera.PostProcess

```
UW.Camera.PostProcess
  Normal | NightVision | ThermalVision | XRay | Drunk | Underwater
  Damaged | Fear | Death | Flashback | DreamSequence
```

### Camera.LOD

```
UW.Camera.LOD
  Ultra | High | Medium | Low | Billboard | Culled
```

---

## 31. UWAnimationTags.h — Animation State Classification

**Path:** `Public/Animation/UWAnimationTags.h`

### Anim.Montage

```
UW.Anim.Montage.Attack
  Light | Heavy | Combo | Special
UW.Anim.Montage.Hit
  Light | Heavy | Knockback | Stagger
UW.Anim.Montage.Death
  Forward | Backward | Left | Right
UW.Anim.Montage
  Interact | Emote | Ability | Reload | Equip | Unequip
```

### Anim.Transition

```
UW.Anim.Transition
  StartMoving | StopMoving | DirectionChange | SpeedChange | StanceChange
  Landing | Takeoff | MountEnter | MountExit
```

### Anim.IK

```
UW.Anim.IK
  FootPlacement | HandGrip | HeadLookAt | AimOffset | WallLean | LedgeGrab | ObjectHold
```

### Anim.Layer

```
UW.Anim.Layer
  Base | UpperBody | LowerBody | FullBody | Additive | Face | Hands
```

---

## 32. UWVFXTags.h — Visual Effects Classification

**Path:** `Public/VFX/UWVFXTags.h`

### VFX.Particle

```
UW.VFX.Particle
  Smoke | Fire | Spark | Dust | Debris | Rain | Snow | Fog | Steam | Blood
  Magic | Electricity | Bubble | Leaf | Ember | Ash | Confetti | Pollen | Firefly
```

### VFX.Decal

```
UW.VFX.Decal
  Blood | Scorch | Crack | Footprint | BulletHole | Scratch | Splatter | Stain | Moss | Frost | Puddle | OilSlick
```

### VFX.Screen

```
UW.VFX.Screen
  Bloom | MotionBlur | ChromaticAberration | Vignette | FilmGrain
  ScreenShake | FlashBang | DamageIndicator | HealIndicator | LevelUpFlash
```

### VFX.Environment

```
UW.VFX.Environment
  GodRays | VolumetricFog | HeatDistortion | Caustics | Aurora | Lightning | Rainbow | Sandstorm | Blizzard
```

---

## 33. UWPersistenceTags.h — Save & Persistence System

**Path:** `Public/Core/UWPersistenceTags.h`

### Persistence.Scope

```
UW.Persistence.Scope
  Session | World | Player | Global | Temporary
```

### Persistence.Priority

```
UW.Persistence.Priority
  Critical | High | Normal | Low | NeverSave
```

### Persistence.Serialization

```
UW.Persistence.Serialization
  Full | Delta | Reference | Procedural | Transient
```

### Persistence.Lifecycle

```
UW.Persistence.Lifecycle
  Created | Modified | Deleted | Archived | Restored
```

---

## 34. UWTutorialTags.h — Tutorial & Onboarding

**Path:** `Public/UI/UWTutorialTags.h`

### Tutorial.Phase

```
UW.Tutorial.Phase
  Welcome | Movement | Camera | Interaction | Combat | Inventory | Crafting | Building | Social | Advanced | Complete
```

### Tutorial.Hint

```
UW.Tutorial.Hint
  Tooltip | WorldMarker | ScreenPrompt | VoiceOver | GhostDemo | HighlightUI | HighlightWorld
```

### Tutorial.State

```
UW.Tutorial.State
  Locked | Available | Active | Complete | Skipped
```

---

## 35. UWCraftingTags.h — Crafting & Recipe System

**Path:** `Public/Crafting/UWCraftingTags.h`

### Crafting.Station

```
UW.Crafting.Station
  Hand | Workbench | Forge | Anvil | Smelter | Loom | AlchemyLab | Kiln | SawMill | Kitchen | EnchantingTable | StoneCutter
```

### Crafting.Process

```
UW.Crafting.Process
  Assemble | Smelt | Forge | Weave | Brew | Cook | Carve | Grind | Distill | Dye | Tan | Enchant
```

### Crafting.Quality

```
UW.Crafting.Quality
  Crude | Poor | Standard | Fine | Superior | Masterwork | Legendary
```

### Crafting.Tier

```
UW.Crafting.Tier
  Basic | Intermediate | Advanced | Expert | Master
```

---

## 36. UWTimeTags.h — Temporal & Duration Classification

**Path:** `Public/Core/UWTimeTags.h`

### Time.Duration

```
UW.Time.Duration
  Instant | Brief | Short | Medium | Long | Extended | Permanent
```

### Time.Frequency

```
UW.Time.Frequency
  Once | Rare | Occasional | Regular | Frequent | Continuous
```

### Time.Schedule

```
UW.Time.Schedule
  EarlyMorning | Morning | Midday | Afternoon | Evening | Night | LateNight | Weekend | Holiday | Any
```

### Time.Trigger

```
UW.Time.Trigger
  OnSpawn | OnDeath | OnDawn | OnDusk | OnInterval | OnDelay | OnSeasonChange | OnMoonPhase
```

---

## 37. UWLogicTags.h — Logic & Conditional Systems

**Path:** `Public/Core/UWLogicTags.h`

### Logic.Gate

```
UW.Logic.Gate
  AND | OR | NOT | XOR | NAND | NOR | XNOR
  FlipFlop | Latch | Counter | Timer | Comparator | Sequencer | Multiplexer | Demultiplexer
```

### Logic.Signal

```
UW.Logic.Signal
  High | Low | Pulse | Rising | Falling | Toggle
```

### Logic.Condition

```
UW.Logic.Condition
  IfTrue | IfFalse | IfEquals | IfGreater | IfLess | IfContains | IfEmpty | IfFull
  IfNear | IfFar | IfDay | IfNight | IfRaining | IfPowered | IfLocked | IfOccupied
```

### Logic.Trigger

```
UW.Logic.Trigger
  OnEnter | OnExit | OnOverlap | OnSignal | OnTimer | OnThreshold
  OnStateChange | OnDestroy | OnCreate | OnActivate | OnDeactivate
```

### Logic.Flow

```
UW.Logic.Flow
  Branch | Merge | Split | Loop | Delay | Gate | Throttle | Debounce | Queue | Stack
```

---

## 38. UWInformationTags.h — Information & Knowledge

**Path:** `Public/Core/UWInformationTags.h`

### Info.Medium

```
UW.Info.Medium
  Text | Image | Audio | Map | Blueprint | Recipe | Scroll | Inscription | Glyph | Hologram | Signal
```

### Info.Language

```
UW.Info.Language
  Common | Ancient | Encrypted | Coded | Musical | Gestural | Pheromonal | Telepathic | Unknown
```

### Info.Domain

```
UW.Info.Domain
  Geography | History | Science | Magic | Combat | Trade | Diplomacy | Religion | Nature | Technology | Culture | Law
```

### Info.Access

```
UW.Info.Access
  Public | Private | Restricted | Sacred | Forbidden | Lost | Discovered | Shared
```

### Info.Reliability

```
UW.Info.Reliability
  Verified | Rumor | Legend | Propaganda | Classified | Outdated | Falsified
```

---

## 39. UWProcGenTags.h — Procedural Generation Classification

**Path:** `Public/Core/UWProcGenTags.h`

### ProcGen.Method

```
UW.ProcGen.Method
  WFC | Perlin | Voronoi | BSP | Cellular | LSystem | MarchingCubes | Poisson | DiamondSquare | Midpoint | Erosion | AgentBased
```

### ProcGen.Constraint

```
UW.ProcGen.Constraint
  Symmetry | Connectivity | Density | Spacing | Gradient | Boundary | Exclusion | Adjacency | Alignment | MinDistance | MaxDistance
```

### ProcGen.Scope

```
UW.ProcGen.Scope
  World | Region | Chunk | Building | Room | Detail | Vegetation | Population | Path | Dungeon | Cave | River | Coastline
```

### ProcGen.Phase

```
UW.ProcGen.Phase
  Terrain | Structure | Vegetation | Population | Detail | Lighting | Navigation | Validation
```

### ProcGen.Quality

```
UW.ProcGen.Quality
  Draft | Preview | Production | Cinematic
```

### ProcGen.Seed

```
UW.ProcGen.Seed
  Random | Fixed | Incremental | Derived | PlayerBased
```

### ProcGen.Distribution

```
UW.ProcGen.Distribution
  Uniform | Clustered | Scattered | Linear | Radial | NoiseWeighted | BiomeWeighted | ElevationWeighted
```

---

## 40. UWSocialTags.h — Deep Social Simulation

**Path:** `Public/Core/UWSocialTags.h`

### Social.Value

```
UW.Social.Value
  Family | Friendship | Loyalty | Honor | Justice | Truth | Freedom | Power | Wealth | Knowledge
  Creativity | Nature | Tradition | Progress | Faith | Craftsmanship | Martial | Commerce | Hedonism | Stoicism
```

### Social.Facet

```
UW.Social.Facet
  Anxiety | Anger | Depression | Confidence | Curiosity | Empathy | Assertiveness | Compliance
  Orderliness | Imagination | Modesty | Trust | Gregariousness | Excitement | Activity
  Altruism | Vulnerability | Immoderation | Dutifulness | Cautiousness
```

### Social.Opinion

```
UW.Social.Opinion
  Admiration | Respect | Trust | Fear | Contempt | Envy | Gratitude | Grudge | Indifference | Loyalty | Rivalry | Mentorship
```

### Social.OpinionSource

```
UW.Social.OpinionSource
  GiftReceived | InsultReceived | CombatAlly | CombatEnemy | TradePartner | BetrayedBy | SavedBy
  SharedMeal | SharedQuest | Rumor | FirstImpression | FamilyTie | ReligionShared | CrimeWitnessed
```

### Social.Status

```
UW.Social.Status
  Outcast | Commoner | Respected | Honored | Noble | Leader | Elder | Outsider | Newcomer | Apprentice | Master | Legend
```
