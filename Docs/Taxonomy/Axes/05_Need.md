# Axis 5: Need — What Does It WANT?

> NPC motivation system based on Maslow's hierarchy. Drives utility AI decisions.
> Objects don't have needs — only NPCs and creatures do.
>
> **Header:** `Public/AI/UWNeedTags.h` (~37 tags)

---

## Need.Physiological (base survival)
```
UW.Need.Physiological
  Hunger | Thirst | Sleep | Warmth | Coolness | Oxygen | Health
```

---

## Need.Safety (security)
```
UW.Need.Safety
  PhysicalSafety | Shelter | WeaponReady | ArmorReady | Escape | ResourceSecurity
```

---

## Need.Social (belonging)
```
UW.Need.Social
  Belonging | Friendship | Romance | FamilyBond | GroupIdentity | Communication
```

---

## Need.Esteem (recognition)
```
UW.Need.Esteem
  Respect | Status | Achievement | Mastery | Recognition | Autonomy
```

---

## Need.Growth (self-actualization)
```
UW.Need.Growth
  Creativity | Exploration | Knowledge | Purpose
```

---

## Need.Drive (personality-driven motivations)
```
UW.Need.Drive
  Curiosity | Greed | Revenge | Duty | Loyalty | SelfPreservation | Altruism | Ambition
```

---

## Maslow Priority

Needs are evaluated in priority order (lower = more urgent):

```
Level 1: Physiological  ← "I'm starving, everything else can wait"
Level 2: Safety          ← "I need shelter from this storm"
Level 3: Social          ← "I want to talk to someone"
Level 4: Esteem          ← "I want to be respected"
Level 5: Growth          ← "I want to learn something new"
Drive:   (personality)   ← "I MUST get revenge" (can override hierarchy)
```

### Urgency Calculation

Each need has a **value** (0.0–1.0) that rises over time or events:
- `Hunger` rises by 0.01/game-minute, faster during combat
- `Safety` spikes to 1.0 when health drops below 30%
- `Drive.Revenge` stays at 1.0 until the target is dead or forgiven

### Connection to Affordances (SATISFIES Relation)

```
Need.Physiological.Hunger (urgency: 0.9)
  → Search: Affordance.Satisfy.Hunger
  → Apple:       weight 0.6  → satisfaction = 0.54
  → CookedMeat:  weight 1.0  → satisfaction = 0.90
  → RawMeat:     weight 0.3  → satisfaction = 0.27
  → Select highest: CookedMeat (0.90)
  → Execute: Affordance.Consume.Eat on CookedMeat
  → Result: Hunger reduced by 0.90
```

The **SATISFIES** relation (see `Relations/Satisfies.md`) maps every `Affordance.Satisfy.*` to `Need.*.*` with a weight.

### Drive vs Hierarchy

Drives can **override** the normal Maslow priority:
- NPC with `Drive.Revenge` at 1.0 may ignore `Need.Physiological.Hunger` at 0.7
- NPC with `Drive.Duty` at 1.0 will guard their post despite `Need.Safety.Escape` at 0.8
- This creates interesting NPC behavior: a loyal guard stays at their post even when wounded

The weight of Drive override is personality-dependent (see `Domains/AI.md` → `AI.Personality`).
