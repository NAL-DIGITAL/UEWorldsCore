# Relation: SATISFIES — Affordance → Need (Utility AI)

> Maps what objects can satisfy which NPC needs, with weighted effectiveness.
> This is the core driver for NPC decision-making in the utility AI system.
>
> **Type:** AI evaluation, scored (runtime)
> **Direction:** Affordance.Satisfy.X → Need.*.X
> **Storage:** DataTable of `FUWTagRelation` with `RelationType = SATISFIES`

---

## Physiological Needs

### Hunger
| Object (via Affordance) | Affordance Tag | → Satisfies | Weight | Notes |
|------------------------|---------------|-------------|--------|-------|
| Cooked Meat | `Affordance.Satisfy.Hunger` | `Need.Physiological.Hunger` | 1.0 | Best food |
| Bread | `Affordance.Satisfy.Hunger` | `Need.Physiological.Hunger` | 0.7 | Good staple |
| Apple/Fruit | `Affordance.Satisfy.Hunger` | `Need.Physiological.Hunger` | 0.6 | Light snack |
| Raw Meat | `Affordance.Satisfy.Hunger` | `Need.Physiological.Hunger` | 0.3 | Risky, low |
| Mushroom | `Affordance.Satisfy.Hunger` | `Need.Physiological.Hunger` | 0.4 | May be poison |

### Thirst
| Object | Affordance Tag | → Satisfies | Weight |
|--------|---------------|-------------|--------|
| Water (clean) | `Affordance.Satisfy.Thirst` | `Need.Physiological.Thirst` | 1.0 |
| Ale | `Affordance.Satisfy.Thirst` | `Need.Physiological.Thirst` | 0.6 |
| Well | `Affordance.Satisfy.Thirst` | `Need.Physiological.Thirst` | 1.0 |
| Pond | `Affordance.Satisfy.Thirst` | `Need.Physiological.Thirst` | 0.5 |
| Potion | `Affordance.Satisfy.Thirst` | `Need.Physiological.Thirst` | 0.3 |

### Sleep/Rest
| Object | Affordance Tag | → Satisfies | Weight |
|--------|---------------|-------------|--------|
| Bed | `Affordance.Satisfy.Rest` | `Need.Physiological.Sleep` | 1.0 |
| Hammock | `Affordance.Satisfy.Rest` | `Need.Physiological.Sleep` | 0.8 |
| Chair | `Affordance.Satisfy.Rest` | `Need.Physiological.Sleep` | 0.3 |
| Bench | `Affordance.Satisfy.Rest` | `Need.Physiological.Sleep` | 0.3 |
| Ground (safe zone) | `Affordance.Satisfy.Rest` | `Need.Physiological.Sleep` | 0.1 |

### Warmth
| Object | Affordance Tag | → Satisfies | Weight |
|--------|---------------|-------------|--------|
| Campfire | `Affordance.Satisfy.Warmth` | `Need.Physiological.Warmth` | 1.0 |
| Fireplace | `Affordance.Satisfy.Warmth` | `Need.Physiological.Warmth` | 1.0 |
| Torch (nearby) | `Affordance.Satisfy.Warmth` | `Need.Physiological.Warmth` | 0.3 |
| Shelter | `Affordance.Provide.Shelter` | `Need.Physiological.Warmth` | 0.5 |

---

## Safety Needs

| Object | Affordance Tag | → Satisfies | Weight |
|--------|---------------|-------------|--------|
| Wall/Structure | `Affordance.Provide.Cover` | `Need.Safety.PhysicalSafety` | 0.7 |
| Shelter | `Affordance.Provide.Shelter` | `Need.Safety.Shelter` | 1.0 |
| Weapon (equipped) | — (Inventory state) | `Need.Safety.WeaponReady` | 1.0 |
| Armor (equipped) | — (Inventory state) | `Need.Safety.ArmorReady` | 1.0 |
| Safe Zone | — (Zone tag) | `Need.Safety.PhysicalSafety` | 1.0 |
| Exit/Door | `Affordance.Traverse.PassThrough` | `Need.Safety.Escape` | 0.6 |

---

## Social Needs

| Object/Actor | Affordance Tag | → Satisfies | Weight |
|-------------|---------------|-------------|--------|
| NPC (friendly) | `Affordance.Social.TalkTo` | `Need.Social.Communication` | 0.8 |
| NPC (friend) | `Affordance.Social.TalkTo` | `Need.Social.Friendship` | 0.6 |
| NPC (family) | `Affordance.Social.TalkTo` | `Need.Social.FamilyBond` | 0.8 |
| Gathering point | `Affordance.Social.GatherAround` | `Need.Social.Belonging` | 0.5 |
| Gift giving | `Affordance.Social.GiveGift` | `Need.Social.Friendship` | 0.4 |
| Trade | `Affordance.Social.TradeWith` | `Need.Social.Communication` | 0.3 |

---

## Esteem Needs

| Action/Event | → Satisfies | Weight | Notes |
|-------------|-------------|--------|-------|
| Kill enemy (combat) | `Need.Esteem.Achievement` | 0.3 | Per kill |
| Complete quest | `Need.Esteem.Achievement` | 0.8 | Major satisfaction |
| Craft masterwork | `Need.Esteem.Mastery` | 0.7 | Skill recognition |
| Win competition | `Need.Esteem.Recognition` | 1.0 | Public event |
| Get compliment | `Need.Esteem.Respect` | 0.4 | Social feedback |
| Earn title | `Need.Esteem.Status` | 0.9 | Persistent |

---

## Growth Needs

| Action/Event | → Satisfies | Weight |
|-------------|-------------|--------|
| Explore new area | `Need.Growth.Exploration` | 0.6 |
| Discover secret | `Need.Growth.Exploration` | 1.0 |
| Read book | `Need.Growth.Knowledge` | 0.5 |
| Discover lore | `Need.Growth.Knowledge` | 0.7 |
| Create art | `Need.Growth.Creativity` | 0.8 |
| Build structure | `Need.Growth.Creativity` | 0.6 |
| Complete life goal | `Need.Growth.Purpose` | 1.0 |

---

## AI Decision Algorithm

```
for each Need (sorted by Maslow priority, then urgency):
    if Need.urgency < threshold: skip

    candidates = WorldQuery(Affordance.Satisfy.{NeedName})

    for each candidate:
        score = candidate.SATISFIES_weight * Need.urgency
        score *= distancePenalty(NPC, candidate)
        score *= safetyModifier(path_to_candidate)
        score *= personalityModifier(NPC.personality)

    bestCandidate = max(candidates, by=score)

    if bestCandidate.score > currentAction.score:
        interrupt current action
        navigate to bestCandidate
        execute appropriate Affordance action
```

### Personality Modifiers

| Personality | Effect on SATISFIES |
|------------|-------------------|
| `AI.Personality.Greedy` | +50% weight for `Need.Esteem.*`, `Need.Drive.Greed` |
| `AI.Personality.Cautious` | +30% weight for `Need.Safety.*` |
| `AI.Personality.Curious` | +40% weight for `Need.Growth.Exploration` |
| `AI.Personality.Compassionate` | +30% weight for `Need.Social.*` |
| `AI.Personality.Brave` | -50% weight for `Need.Safety.Escape` |

---

## Notes

- SATISFIES weights are defaults — GameFeaturePlugins can override per-game
- The urgency threshold prevents NPCs from constantly eating when 1% hungry
- Distance penalty ensures NPCs prefer nearby objects (inverse square)
- Safety modifier prevents NPCs from walking through danger for minor needs
- Drive overrides can bypass the Maslow hierarchy (see `Axes/05_Need.md`)
