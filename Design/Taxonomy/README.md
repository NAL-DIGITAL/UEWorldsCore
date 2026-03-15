# UEWorldsCore — Tag Taxonomy Design

> Canonical reference for the 5-axis classification system and all gameplay tags.

## 5-Axis Classification System

Every object, actor, and entity in the world is classified across **5 formal axes**:

| # | Axis | Question | Header File | Example |
|---|------|----------|-------------|---------|
| 1 | **Taxonomy** | What IS it? | `UWTaxonomyTags.h` | `UW.Taxonomy.Category.Furniture.Chair` |
| 2 | **Property** | What does it HAVE? | `UWPropertyTags.h` | `UW.Property.Physical.Breakable` |
| 3 | **Affordance** | What CAN you DO with it? | `UWAffordanceTags.h` | `UW.Affordance.Traverse.SitOn` |
| 4 | **State** | What CONDITION is it in? | `UWGameplayTags.h` | `UW.State.Primitive.Active` |
| 5 | **Need** | What does it WANT? | `UWNeedTags.h` | `UW.Need.Physiological.Hunger` |

### How It Works — Chair Example

```
TAXONOMY:   UW.Taxonomy.Category.Furniture.Chair
PROPERTY:   UW.Property.Physical.Breakable, UW.Property.Social.Sittable
AFFORDANCE: UW.Affordance.Traverse.SitOn, UW.Affordance.Satisfy.Rest
STATE:      UW.State.Primitive.Inactive  (current condition)
NEED:       (objects don't have needs — only NPCs do)
```

### AI Reasoning Chain

```
NPC has Need.Physiological.Sleep → high urgency
  → Search: Affordance.Satisfy.Rest
  → Found: Bed (Affordance.Satisfy.Rest, weight=1.0)
  → Found: Chair (Affordance.Satisfy.Rest, weight=0.3)
  → Check State: Bed is State.Primitive.Occupied
  → Fallback: Chair is State.Primitive.Inactive → SitOn → Rest partially satisfied
```

## Directory Structure

```
Design/Taxonomy/
├── README.md                ← This file
├── Axes/                    ← 5 formal classification axes
│   ├── 01_Taxonomy.md       ← What IS it (object classification)
│   ├── 02_Property.md       ← What does it HAVE (behavioral properties)
│   ├── 03_Affordance.md     ← What CAN you DO (agent-object interactions)
│   ├── 04_State.md          ← What CONDITION is it in (runtime states)
│   └── 05_Need.md           ← What does it WANT (NPC motivation, utility AI)
├── Domains/                 ← System-specific tag groups (not axes, but scoped tags)
│   ├── Signal.md            ← Signal bus event taxonomy
│   ├── AI.md                ← AI cognition, brains, emotions, perception
│   ├── Combat.md            ← Abilities, effects, damage, attributes
│   ├── Environment.md       ← Weather, time, biome, season
│   ├── Interaction.md       ← Player-world interaction types
│   ├── Quest.md             ← Quests, objectives, progression
│   ├── Navigation.md        ← Spatial zones, navigation, landmarks
│   ├── Action.md            ← NPC/player action classification
│   ├── Strategy.md          ← Strategic goals, strategies
│   ├── Faction.md           ← Factions, reputation, relationships
│   ├── Audio.md             ← Surface types, reverb, sound categories
│   ├── Net.md               ← Networking: replication, relevancy
│   ├── Physics.md           ← Physics simulation properties
│   ├── Reaction.md          ← Material interactions/reactions
│   ├── Biological.md        ← Ecological/biological systems
│   ├── Energy.md            ← Energy/power systems
│   ├── Spatial.md           ← Geometric classification
│   ├── Construction.md      ← Structural engineering tags
│   ├── Camera.md            ← Camera, view, rendering
│   ├── Animation.md         ← Animation state classification
│   ├── VFX.md               ← Visual effects classification
│   ├── Persistence.md       ← Save/persistence system
│   ├── Tutorial.md          ← Tutorial/onboarding
│   ├── Crafting.md          ← Crafting/recipe system
│   ├── Time.md              ← Temporal/duration classification
│   ├── Logic.md             ← Logic gates, conditions, triggers
│   ├── Information.md       ← Information carriers, knowledge
│   ├── ProcGen.md           ← Procedural generation
│   ├── Social.md            ← Deep social simulation
│   ├── GameplayCore.md      ← Core: scoring, equipment, damage, teams
│   ├── Preset.md            ← Object preset identifiers
│   ├── Module.md            ← Gameplay modules, genre templates
│   ├── Accessibility.md     ← Accessibility features
│   ├── ContentRating.md     ← Content classification (ESRB/PEGI)
│   ├── GameMode.md          ← Game mode configuration
│   ├── UGC.md               ← User-generated content metadata
│   ├── Vehicle.md           ← [NEW] Vehicle simulation tags
│   ├── Dialogue.md          ← [NEW] Dialogue/conversation tags
│   ├── Stealth.md           ← [NEW] Stealth/infiltration tags
│   └── Puzzle.md            ← [NEW] Puzzle mechanics tags
└── Relations/               ← Cross-axis tag relation rules
    ├── Implications.md      ← IMPLIES: Taxonomy → Property/Affordance (static)
    ├── Reactions.md          ← REACTS: Signal + Property → State/Effect (dynamic)
    └── Satisfies.md          ← SATISFIES: Affordance → Need (utility AI)
```

## Tag Convention

- All tags use `UW.` prefix
- Declared as `extern UEWORLDSCORE_API FNativeGameplayTag` in `namespace UWTags`
- Hierarchy: `UW.Domain.Subdomain.Leaf` (PascalCase, 3-4 segments, max 5)
- Formal axes are universal (apply to all objects)
- Domain tags are scoped (apply to specific systems)

## Relation Types

| Type | Pattern | When | Example |
|------|---------|------|---------|
| **IMPLIES** | Taxonomy → Property/Affordance | Static, at classification time | Chair IMPLIES Sittable, Breakable |
| **REACTS** | Signal + Property → State/Effect | Dynamic, at runtime | Fire + Flammable → Burning |
| **SATISFIES** | Affordance → Need | AI utility, at decision time | SitOn SATISFIES Rest (0.3) |

Relations are stored in DataTables (`FUWTagRelation` structs), extensible via GameFeaturePlugins.

## Current Stats

| Metric | Value |
|--------|-------|
| Existing tag files | 40 |
| New tag files (planned) | 4 critical + 3 optional |
| Total tags (existing) | ~2,933 |
| Total tags (with expansions) | ~3,293 |
| Formal axes | 5 |
| Domain tag groups | 37+ |
| Relation rules | ~200+ (estimated) |
