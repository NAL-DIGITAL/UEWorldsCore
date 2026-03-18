# Domain: Signal — Event Bus Taxonomy

> Decoupled event tags for the Signal System (`FUWSignalPayload`).
> Primitives communicate via signals — no direct references.
>
> **Header:** `Public/Core/UWSignalTags.h` (~185 tags)

---

## Signal.Combat
```
UW.Signal.Combat
  Damage | Kill | Death | Heal | Revive | AbilityUsed | AbilityEnded
  ShieldBroken | ShieldActivated | CriticalHit | Blocked | Parried | Dodged | Missed
  WeaponSwapped | ReloadStarted | ReloadComplete | OutOfAmmo | Combo | Finisher
```

## Signal.Inventory
```
UW.Signal.Inventory
  ItemAdded | ItemRemoved | ItemEquipped | ItemUnequipped | ItemUsed | ItemDropped
  ItemCrafted | ItemUpgraded | ItemBroken | ItemRepaired | InventoryFull | LootCollected
```

## Signal.Scoring
```
UW.Signal.Scoring
  ScoreChanged | LeaderChanged | ObjectiveComplete | WinCondition | MilestoneReached | BountyPlaced | BountyClaimed
```

## Signal.Quest
```
UW.Signal.Quest
  QuestStarted | QuestComplete | QuestFailed | QuestAbandoned | ObjectiveProgress | ObjectiveComplete
  QuestDiscovered | QuestUpdated | DialogStarted | DialogChoice | DialogEnded
```

## Signal.Movement
```
UW.Signal.Movement
  ZoneEntered | ZoneLeft | Teleported | Launched | Mounted | Dismounted | Landed
  FallDamage | StaminaDepleted | StaminaRecovered | SpeedChanged | PathBlocked | EnteredWater | ExitedWater
```

## Signal.Interaction
```
UW.Signal.Interaction
  Started | Complete | Cancelled | ChoiceMade | Unlocked | Locked | Examined | Activated | Deactivated
```

## Signal.Environment
```
UW.Signal.Environment
  SwitchToggled | DoorOpened | DoorClosed | DoorLocked | DoorUnlocked | TimerExpired
  SpawnerTriggered | ObjectDestroyed | ObjectSpawned | TrapTriggered | ExplosionOccurred
  WeatherChanged | TimeOfDayChanged | LightToggled | FireStarted | FireExtinguished | FloodStarted | StructureCollapsed
```

## Signal.Social
```
UW.Signal.Social
  ChatMessage | EmotePlayed | TradeStarted | TradeComplete | TradeCancelled
  GroupJoined | GroupLeft | GroupCreated | GroupDisbanded
  FriendAdded | FriendRemoved | VoiceStarted | VoiceStopped | PingSent | GiftSent | Applauded
```

## Signal.AI
```
UW.Signal.AI
  ThreatDetected | ThreatLost | ObjectDiscovered | GoalChanged | BrainSwitched | MemoryFormed
  ActionDecided | StrategyChanged | SLMFallback | SLMResponse | LLMRequest | LLMResponse | LLMFailed
  PatrolCompleted | AlertStateChanged | TargetChanged | MoodChanged | RelationshipChanged
```

## Signal.Match
```
UW.Signal.Match
  MatchCreated | MatchStarted | PhaseChanged | MatchEnded | MatchAbandoned
  PlayerJoined | PlayerLeft | PlayerReady | TeamChanged
  RoundStarted | RoundEnded | OvertimeStarted | SuddenDeath | VoteStarted | VoteEnded
```

## Signal.Economy
```
UW.Signal.Economy
  CurrencyChanged | PurchaseMade | SaleCompleted | TradeComplete
  AuctionStarted | AuctionBid | AuctionEnded | PriceChanged | RewardGranted | TaxCollected
```

## Signal.Progression
```
UW.Signal.Progression
  XPGained | LevelUp | SkillUnlocked | SkillUpgraded | AchievementEarned | AchievementProgress
  TitleEarned | ReputationChanged | RecipeUnlocked | AreaDiscovered | LoreDiscovered
```

## Signal.Vehicle
```
UW.Signal.Vehicle
  Entered | Exited | Destroyed | DamageTaken | FuelDepleted | Repaired | Boosted
```

## Signal.Building
```
UW.Signal.Building
  PlacementStarted | PlacementComplete | Demolished | Upgraded | Repaired | BlueprintUnlocked
```

## Signal.Survival
```
UW.Signal.Survival
  HungerChanged | ThirstChanged | TemperatureChanged | HungerCritical | ThirstCritical
  Hypothermia | Overheating | RestNeeded | Rested | DiseaseContracted | DiseaseCured
```

---

## [PLANNED] New Signal Domains

### Signal.Dialogue
```
UW.Signal.Dialogue
  DialogStarted | DialogEnded | ChoiceMade | PersuasionAttempt | PersuasionSuccess
  PersuasionFailed | BranchSelected | TopicExhausted
```

### Signal.Stealth
```
UW.Signal.Stealth
  DetectionChanged | AlertRaised | AlertCleared | DisguiseChanged
  NoiseGenerated | CoverTaken | CoverLeft
```

### Signal.Puzzle
```
UW.Signal.Puzzle
  PuzzleStarted | PuzzleCompleted | PuzzleFailed | PuzzleReset | HintRevealed
```

### Signal.Companion
```
UW.Signal.Companion
  CompanionSummoned | CompanionDismissed | CompanionLevelUp | CompanionDied
  CompanionMoodChanged | CompanionAbilityUsed
```

### Signal.Construction
```
UW.Signal.Construction
  StructurePlaced | StructureCompleted | StructureDamaged | StructureDestroyed
  StructureUpgraded | PowerConnected | PowerLost | WaterConnected
```
