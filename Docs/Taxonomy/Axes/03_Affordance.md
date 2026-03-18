# Axis 3: Affordance — What CAN You DO With It?

> Agent-object affordances. What actions an agent (player/NPC) can perform on/with an object.
> Inspired by SOMA (perceptual affordance theory in cognitive science).
>
> **Header:** `Public/Taxonomy/UWAffordanceTags.h` (~91 tags)

---

## Grasp (manipulation)
```
UW.Affordance.Grasp
  Pickup | Carry | Throw | Wield | Push | Pull | Rotate | Stack | Attach | Detach
```

---

## Traverse (movement)
```
UW.Affordance.Traverse
  WalkOn | SitOn | LieOn | ClimbOn | HangFrom | SwingFrom | SlideDown | JumpOver
  CrawlUnder | PassThrough | SwimIn | DiveInto | TeleportVia
```

---

## Contain (storage)
```
UW.Affordance.Contain
  PutInto | TakeFrom | Fill | Empty | Store
```

---

## Transform (crafting/modification)
```
UW.Affordance.Transform
  Cut | Break | Crush | Melt | Freeze | Burn | Cook | Brew | Forge | Carve
  Weave | Mix | Combine | Refine | Disassemble | Repair | Upgrade | Enchant
```

---

## Consume (using up)
```
UW.Affordance.Consume
  Eat | Drink | Inhale | Read | Fuel | Absorb
```

---

## Activate (triggering)
```
UW.Affordance.Activate
  Toggle | Press | Pull | Turn | Insert | Unlock | Ignite | Extinguish | Aim | Fire | Reload | Charge
```

---

## Provide (passive supply)
```
UW.Affordance.Provide
  Light | Heat | Shelter | Cover | Concealment | Shade | Power | Sound | Information | Healing | Oxygen
```

---

## Satisfy (need fulfillment — connects to Axis 5: Need)
```
UW.Affordance.Satisfy
  Hunger | Thirst | Rest | Warmth | Safety | Social | Entertainment | Knowledge | Hygiene | Comfort
```

---

## Social (NPC-to-NPC/player)
```
UW.Affordance.Social
  TalkTo | TradeWith | GiveGift | Command | Follow | GatherAround
```

---

## Key Role in the System

Affordances are the **AI decision layer**. When an NPC has a Need, it searches for objects with matching `Affordance.Satisfy.*` tags:

```
NPC Need: Need.Physiological.Hunger (urgency: 0.8)
  → Search world for: Affordance.Satisfy.Hunger
  → Results:
      Apple    → Affordance.Satisfy.Hunger (weight 0.6)
      CookedMeat → Affordance.Satisfy.Hunger (weight 1.0)
      Raw Meat  → Affordance.Satisfy.Hunger (weight 0.3)
  → Check Property: CookedMeat has Property.Inventory.Consumable ✓
  → Check State: CookedMeat is NOT State.Primitive.Depleted ✓
  → Decision: Eat CookedMeat
```

The SATISFIES relation maps: `Affordance.Satisfy.X` → `Need.*.X` with a weight (0.0–1.0).
