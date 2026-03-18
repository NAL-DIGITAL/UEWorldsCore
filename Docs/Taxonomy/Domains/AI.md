# Domain: AI — NPC Cognition

> AI brain types, emotions, personality, perception, memory, and behavior tags.
> Powers the 5-tier cognitive architecture for NPCs.
>
> **Header:** `Public/AI/UWAITags.h` (~167 tags)

---

## Brain (archetype)
```
UW.Brain
  Combat | Guardian | Social | Explorer | Merchant | Tester | Farmer | Builder | Healer
  Thief | Hunter | Patrol | Companion | Civilian | Boss | Minion | Custom
```

## AI.Emotion
```
UW.AI.Emotion
  Neutral | Happy | Sad | Angry | Afraid | Surprised | Disgusted | Curious | Bored | Excited
  Anxious | Confident | Desperate | Grateful | Jealous | Proud | Ashamed | Suspicious | Amused | Nostalgic
```

## AI.Disposition (toward other actors)
```
UW.AI.Disposition
  Friendly | Neutral | Unfriendly | Hostile | Fearful | Adoring | Respectful
  Contemptuous | Indifferent | Cautious | Trusting | Distrusting | Loyal | Treacherous
```

## AI.Role (world function)
```
UW.AI.Role
  Merchant | Guard | Innkeeper | Blacksmith | Healer | QuestGiver | Farmer | Noble | Beggar | Thief
  Priest | Scholar | Soldier | Commander | Scout | Bard | Hunter | Fisher | Miner | Alchemist
  Cook | Tailor | Courier | Child | Elder | Boss | Miniboss | Companion | Follower
```

## AI.AlertState
```
UW.AI.AlertState
  Unaware | Relaxed | Suspicious | Alert | Combat | Searching | Fleeing | Panicked
```

## AI.Personality
```
UW.AI.Personality
  Brave | Cowardly | Aggressive | Cautious | Greedy | Generous | Loyal | Selfish | Patient | Impulsive
  Intelligent | Foolish | Honest | Deceptive | Compassionate | Cruel | Curious | Stubborn | Humorous | Serious
```

## AI.Perception

### Sight
```
UW.AI.Perception.Sight
  Player | Enemy | Ally | Object | Projectile
```

### Hearing
```
UW.AI.Perception.Hearing
  Footsteps | Gunshot | Explosion | Voice | Alarm | Ambient
```

### Touch
```
UW.AI.Perception.Touch
  Damage | Proximity
```

### Smell
```
UW.AI.Perception.Smell
  Food | Fire | Blood
```

## AI.Memory

### Episode
```
UW.AI.Memory.Episode
  Combat | Social | Discovery | Trade | Death | Injury | Help | Betrayal
```

### Outcome
```
UW.AI.Memory.Outcome
  Success | Failure | Neutral | Fled | Survived
```

## AI.Behavior
```
UW.AI.Behavior
  Idle | Patrol | Guard | Chase | Flee | Attack | Defend | Search | Investigate | Hide
  Loot | Trade | Craft | Farm | Fish | Mine | Cook | Sleep | Eat | Drink
  Pray | Converse | Wander | Follow | Escort | Retreat | Rally | Ambush | Heal | Repair | Build
```

---

## [PLANNED] Expansions

### AI.Behavior (new)
```
  Drive | Pilot | Steer | Dock | Park
  Sneak | Disguise | Pickpocket | Assassinate
  SolvePuzzle | OperateMachinery | Perform
```

### AI.Role (new)
```
  Driver | Pilot | Captain | Engineer | Performer | Detective | Spy
  Diplomat | Warden | Jailer | Prisoner | Gladiator
```
