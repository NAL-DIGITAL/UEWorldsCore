# Domain: Combat — Abilities, Effects & Attributes

> GAS integration tags for the ability system, status effects, attributes, and cooldowns.
>
> **Header:** `Public/Abilities/UWAbilityTags.h` (~113 tags)

---

## Ability.Melee
```
UW.Ability.Melee
  Light | Heavy | Combo | Charge | Spin | Thrust | Cleave
```

## Ability.Ranged
```
UW.Ability.Ranged
  Shot | Burst | Charge | Spread | Beam | Lob
```

## Ability (general)
```
UW.Ability
  Throw | Block | Parry | Dodge | Dash | Jump | DoubleJump | WallJump | Interact | UseItem
  Summon | Teleport | Stealth | Taunt | Ultimate | Passive
```

## Ability.Heal
```
UW.Ability.Heal
  Self | Target | Area
```

## Ability.Buff
```
UW.Ability.Buff
  Self | Target | Area
```

## Ability.Debuff
```
UW.Ability.Debuff
  Target | Area
```

---

## Effect.Damage
```
UW.Effect.Damage
  Instant | OverTime
```

## Effect.Heal
```
UW.Effect.Heal
  Instant | OverTime
```

## Effect.Buff
```
UW.Effect.Buff
  Speed | Damage | Defense | CritChance | AttackSpeed | Regen | Resistance | Lifesteal
```

## Effect.Debuff
```
UW.Effect.Debuff
  Slow | Weaken | Vulnerable | Blind | Silence | Root | Stun | Fear | Charm | Taunt
  Sleep | Confuse | Curse | Poison | Bleed | Burn | Freeze | Shock
```

## Effect (general)
```
UW.Effect
  Shield | Immunity | Cleanse | Resurrect | Stealth | Reveal
```

---

## Attribute
```
UW.Attribute
  Health | MaxHealth | Shield | MaxShield | Stamina | MaxStamina | Mana | MaxMana
  BaseDamage | AttackSpeed | CritChance | CritMultiplier | Armor | DamageReduction | BlockEfficiency
  MoveSpeed | JumpHeight | SprintMultiplier | StaminaRegen | ManaRegen | HealthRegen
  Level | Experience | Hunger | Thirst | Temperature | Sanity
  Strength | Dexterity | Intelligence | Charisma | Luck | Perception | Endurance
```

---

## Cooldown
```
UW.Cooldown
  Global | Melee | Ranged | Ability | Ultimate | Item | Dodge | Heal
```
