# Genre Modules Reference

15 new genre and algorithmic modules added 2026-05-13. Total: 22.7K LOC across 5 algorithmic systems and 10 genre mechanics.

## Quick Index

**Algorithmic Systems** (reusable, cross-genre):
- Crowd+Formation (RTS unit control, boids)
- BTPP (Behavior Tree++ XML-authored AI)
- Incremental+BigNumber (idle/clicker progression)
- QuestGen (procedural quest generation)
- AdvancedVehicle (Pacejka physics, drift)

**Genre Mechanics** (gameplay subsystems):
- Match-3 (puzzle grid with cascades)
- Stacking (Tetris-like falling blocks)
- Auto-Battler (TFT-style autochess)
- Asymmetric (Hunter vs Survivors, coop)
- Fog of War (per-team visibility)
- Time Rewind (snapshots, world freeze)
- NPC Affinity (relationship tracking)
- Cooking (recipe-based crafting)
- Tech Tree (research with DAG)
- Flight (6DoF movement)

---

## Algorithmic Systems

### UWAI/Crowd — RTS Unit Selection & Formations

Provides high-density unit control with formation geometry and boids-based movement.

**Components:**
- `UWCrowdComponent` — Attached to units, manages crowd state and messaging
- `UWFormationComponent` — Formation shape definition (Line, Wedge, Box, Column, Free)
- `UWCrowdSubsystem` — Global coordinator, selection grid, formation solver
- `UWCrowdSelectionComponent` — 2D marquee selection, tag-based filtering

**Key Classes:**
```cpp
enum class EUWFormationType {
    Line,           // Single file
    Wedge,          // Triangular with leader apex
    Box,            // Rectangle, dense
    Column,         // Vertical stack (for flying units)
    Free            // No formation, individual movement
};

USTRUCT()
struct FUWFormationSlot {
    FVector RelativeOffset;   // Offset from formation center
    AActor* AssignedUnit;
    int32 SlotIndex;
};

// Boids forces
float SeparationRadius;       // Avoid crowding
float AlignmentRadius;        // Match heading
float CohesionRadius;         // Move toward center
```

**Example (C++):**
```cpp
// Get subsystem
UWCrowdSubsystem* CrowdSys = GetGameInstance()->GetSubsystem<UWCrowdSubsystem>();

// Select units (marquee)
TArray<AActor*> SelectedUnits = CrowdSys->GetUnitsInRect(FVector2D(100, 100), FVector2D(500, 500));

// Apply formation
FUWFormationData Formation;
Formation.Type = EUWFormationType::Wedge;
Formation.Spacing = 200.0f;
Formation.LeaderUnit = SelectedUnits[0];
CrowdSys->ApplyFormation(SelectedUnits, Formation);

// Move formation to destination
CrowdSys->MoveFormationTo(SelectedUnits, DestinationLocation);
```

**Example (Blueprint):**
1. Drag `UWCrowdComponent` onto unit pawn
2. In Level Editor, place 10+ units
3. Use AI Editor to execute:
   ```lua
   local units = uw.get_actors_in_radius(5000, 0, 0, 3000)
   uw.progress("Selected " .. #units .. " units")
   ```
4. Formation commands via signals to subsystem

**Tags:** `UW.AI.Crowd.Selected`, `UW.AI.Crowd.Moving`, `UW.AI.Formation.Active`

**Limits:** Max 256 units per formation before spatial grid lookup degrades

---

### UWAI/BTPP — Behavior Tree++ (XML-Authored)

Port of Behavior Tree++ library with Unreal integration. XML-defined reactive trees with 9 node types.

**Supported Node Types:**
- **Composites:** Sequence, Fallback (Selector), Parallel, ReactiveSequence
- **Decorators:** Loop, Until, Timeout, Inverter, OnceUntilSuccess, OnceUntilFailure
- **Actions:** Wait, Log, SetProperty, SendSignal, CustomAction
- **Blackboard:** Shared variable store per tree instance

**Tree Asset (UWBTTreeAsset):**
```xml
<behavior_tree>
  <root type="Sequence">
    <node type="Parallel">
      <node type="Sequence">
        <node type="Action" name="PathFind" class="/Script/AI.UWBTActionPathfind" />
        <node type="Decorator" type="Loop" count="5">
          <node type="Action" name="MoveToTarget" />
        </node>
      </node>
      <node type="Fallback">
        <node type="Action" name="AttackIfInRange" />
        <node type="Action" name="FleeIfHealthLow" />
      </node>
    </node>
  </root>
</behavior_tree>
```

**Key Classes:**
```cpp
class UWBTNode {
    virtual EUWBTStatus Tick(float DeltaTime);
};

class UWBTBlackboard {
    void SetValue(FName Key, const FString& Value);
    FString GetValue(FName Key);
};

class UWBTTreeComponent : public UActorComponent {
    UPROPERTY(EditAnywhere) class UWBTTreeAsset* TreeAsset;
    void StartTree();
    void StopTree();
};

class UWBTTreeAsset : public UDataAsset {
    void LoadFromXML(const FString& XMLPath);
    class UWBTNode* GetRootNode();
};
```

**Example (Blueprint + XML):**
1. Create `UWBTTreeAsset` data asset
2. Author XML in external editor (Groot compatibility)
3. Point asset to XML file
4. Add `UWBTTreeComponent` to AI pawn
5. Call `StartTree()` at begin play

**Loading from Lua:**
```lua
uw.set_property(npc_id, "BehaviorTreeAsset", "/Game/MyAI/PatrolTree.uasset")
```

**Tags:** `UW.AI.BehaviorTree.Running`, `UW.AI.BehaviorTree.Paused`

**Design constraint:** Tree depth max 32 nodes; exceeds causes parse failure

---

### UWProgression/Incremental — Idle/Clicker Systems

Progression through number growth, automation generators, and prestige cycles.

**Key Classes:**
```cpp
// Astronomical number representation
USTRUCT()
struct FUWBigNumber {
    int64 Mantissa;      // 1.0 to 9.999... (scaled to int64)
    int32 Exponent;      // 10^N multiplier
    
    FUWBigNumber operator+(const FUWBigNumber& Other);
    FUWBigNumber operator*(const FUWBigNumber& Other);
    FString ToString();  // "1.23e456"
};

class UWIncrementalSubsystem : public UWorldSubsystem {
    // Generators (passive income)
    void AddGenerator(const FString& GeneratorID, FUWBigNumber RatePerSecond);
    
    // Upgrades (cost scaling, 1.1x or custom formula)
    void PurchaseUpgrade(const FString& UpgradeID, int32 Tier);
    FUWBigNumber GetUpgradeCost(const FString& UpgradeID, int32 NextTier);
    
    // Prestige (reset for multiplier bonus)
    FUWBigNumber CalculatePrestigeBenefit();
    void PrestigeReset(float MultiplierBonus);
};

class UWClickerComponent : public UActorComponent {
    UPROPERTY() FUWBigNumber CurrentValue;
    void OnClicked();   // Increment by ClickPower
    void AutomateClick(float IntervalSeconds);
};
```

**Typical Progression Curve:**
1. **Early** (1-1000): Manual clicks, first generators unlock
2. **Mid** (1K-1M): Upgrades, multiple generator types, automation accelerates
3. **Late** (1M+): Prestige cycles grant 2-10x multiplier, reset loop repeats
4. **Endgame** (1e100+): BigNumber kicks in, exponential growth

**Example (C++):**
```cpp
UWIncrementalSubsystem* Incremental = GetGameInstance()->GetSubsystem<UWIncrementalSubsystem>();

// Add 10 clicks per second generator
Incremental->AddGenerator("AutoClicker", FUWBigNumber(10, 0));

// Buy an upgrade: cost scales 1.1^tier
FUWBigNumber Cost = Incremental->GetUpgradeCost("ClickMultiplier", 5);
if (PlayerGold >= Cost) {
    Incremental->PurchaseUpgrade("ClickMultiplier", 5);
}

// Check prestige bonus
FUWBigNumber PrestigeReward = Incremental->CalculatePrestigeBenefit();
```

**Tags:** `UW.Progression.Incremental.Active`, `UW.Progression.Prestige.Unlocked`

**Persistence:** Saves to UWSaveGame with all generator counts, upgrade tiers, prestige multiplier

---

### UWProgression/QuestGen — Procedural Quest Generation

Grammar-based quest generation using Tracery expansion with 5 baked motifs.

**Key Classes:**
```cpp
class UWQuestGenSubsystem : public UWorldSubsystem {
    FUWQuestDefinition GenerateQuest(const FString& MotifName, int32 Difficulty);
    void ExpandGrammar(const FString& RuleName, FString& Output);
};

class UWTraceryExpander {
    void LoadRules(const TMap<FString, TArray<FString>>& Rules);
    FString Expand(const FString& Input);  // "A #noun# is #adjective#"
};

class UWQuestTemplateLibrary : public UDataAsset {
    UPROPERTY() TMap<FString, class UWQuestMotif*> Motifs;
};

class UWQuestMotif {
    enum class EMotifType {
        Kill,           // Defeat N enemies
        Gather,         // Collect N items
        Deliver,        // Bring item to NPC
        Escort,         // Guide NPC to location
        Investigate     // Find clue, solve puzzle
    };
    
    EMotifType Type;
    TMap<FString, FString> GrammarRules;
    FString TextTemplate;  // "Slay #count# #enemy_type#"
};
```

**Built-in Motifs (5):**
1. **Kill** — "Slay 5 #creature# in #location#"
2. **Gather** — "Collect 8 #resource# and bring to #npc#"
3. **Deliver** — "Deliver #item# from #npc_a# to #npc_b#"
4. **Escort** — "Guard #npc# from #location_a# to #location_b#"
5. **Investigate** — "Find #clue_item# hidden in #location#"

**Example (C++):**
```cpp
UWQuestGenSubsystem* QuestGen = GetGameInstance()->GetSubsystem<UWQuestGenSubsystem>();

// Generate a random kill quest
FUWQuestDefinition MyQuest = QuestGen->GenerateQuest("Kill", 2);
// Output: "Slay 7 Skeleton in Crypt"
//         Objectives: [Objective_0: Kill 7 Skeleton]
//         Reward: 250 XP + 100 Gold

// Expand custom grammar
FString Narrative = "You must #action# #object# #preposition# #location#";
QuestGen->ExpandGrammar(Narrative);
// Output: "You must steal gold from the Tower"
```

**Example (Lua):**
```lua
local quest = uw.generate_quest("Gather", 3)
uw.progress("Quest: " .. quest.Description)
uw.add_quest(player_id, quest)
```

**Tags:** `UW.Quest.Generated`, `UW.Quest.Active`, `UW.Quest.Motif.Kill/Gather/Deliver/Escort/Investigate`

**Design:** Motifs are extensible via blueprint subclass of UWQuestMotif

---

### UWGameplay/VehicleAdvanced — Pacejka Tire Physics & Drift

Advanced vehicle model with Pacejka tire behavior, engine simulation, and drift mechanics.

**Key Classes:**
```cpp
class UWTireMath {
    // Pacejka Magic Formula
    float CalculateLateralForce(float SlipAngle, float NormalForce);
    float CalculateLongitudinalForce(float SlipRatio, float NormalForce);
    
    // Tire parameters (loaded from preset)
    float B, C, D, E;  // Pacejka coefficients
};

struct FUWAdvancedVehicleWheel {
    float SlipAngle;        // Rad, between wheel and velocity
    float SlipRatio;        // 0 = rolling, 1 = locked, -1 = spinning
    float NormalForce;
    FVector LateralForce;
    FVector LongitudinalForce;
};

class UWAdvancedVehicleComponent : public UActorComponent {
    // Engine
    float CurrentRPM;
    int32 CurrentGear;
    bool bAutoShift;
    
    // Transmission
    UPROPERTY() class UWTransmissionPreset* Transmission;
    
    // Input
    void SetThrottle(float Value);
    void SetBrake(float Value);
    void SetSteering(float Value);
    
    // Drift state
    UPROPERTY(BlueprintReadOnly) bool bDrifting;
    UPROPERTY(BlueprintReadOnly) float DriftScore;
    void ResetDriftScore();
};

UENUM()
enum class EUWVehiclePreset {
    Sport,      // High acceleration, responsive steering
    Drift,      // Loose rear grip, easy to initiate
    Offroad,    // High suspension, lower top speed
    Truck,      // Heavy, high torque
    Hypercar    // Minimum mass, maximum speed
};
```

**Preset Tuning (5 defaults):**

| Preset | Mass (kg) | TopSpeedKMH | Acceleration | Traction | DriftEase |
|--------|-----------|-------------|--------------|----------|-----------|
| Sport | 1200 | 280 | 0.9 | 0.95 | 0.3 |
| Drift | 1300 | 240 | 0.7 | 0.85 | 0.95 |
| Offroad | 1600 | 180 | 0.6 | 1.1 | 0.5 |
| Truck | 2500 | 160 | 0.4 | 1.2 | 0.2 |
| Hypercar | 1000 | 380 | 1.0 | 0.98 | 0.4 |

**Example (C++):**
```cpp
UWAdvancedVehicleComponent* Vehicle = MyVehicle->FindComponentByClass<UWAdvancedVehicleComponent>();

// Load preset
Vehicle->LoadPreset(EUWVehiclePreset::Drift);
Vehicle->bAutoShift = true;

// Manual control
Vehicle->SetThrottle(1.0f);
Vehicle->SetSteering(UMath::Sin(GetWorld()->GetTimeSeconds()) * 0.5f);

// Check drift state
if (Vehicle->bDrifting) {
    DriftScore += DeltaTime * 10.0f;
}
```

**Tags:** `UW.Vehicle.Drifting`, `UW.Vehicle.HighSpeed`, `UW.Vehicle.Offroad`

**Physics:** Integrated with Chaos Vehicle plugin; Pacejka applied per-wheel per-tick

---

## Genre Mechanics

### UWGameplay/Puzzles/MatchThree

8x8 match-3 grid with cascades, special pieces, and combo multipliers.

**Key Classes:**
```cpp
class UWMatchThreeBoardComponent : public UActorComponent {
    UPROPERTY() FUWMatchThreeBoard Board;  // 8x8 grid
    
    void SwapPieces(FIntPoint Pos1, FIntPoint Pos2);
    void ClearMatches();
    void ApplyCascade();
    
    // Events
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_Two(FOnMatchThreeMatch, int32, NumPieces, int32, Score);
    FOnMatchThreeMatch OnMatch;
};

USTRUCT()
struct FUWMatchThreeCell {
    enum class EPieceType {
        None, Red, Blue, Green, Yellow, Purple, Bomb, Wildcard
    };
    EPieceType Type;
    int32 ComboCount;
};
```

**Piece Types:**
- Standard (6 colors)
- Bomb (clears 3x3 area)
- Wildcard (matches any color)
- Special (cascades trigger others)

**Signal Behavior:**
- **IN:** "Swap" with CustomFloats X1, Y1, X2, Y2 (grid coords)
- **OUT:** "OnMatch" (when 3+ match), "OnCascade" (cascade step), "OnGameOver" (grid full)

**Example (C++):**
```cpp
UWMatchThreeBoardComponent* Board = MyPrimitive->FindComponentByClass<UWMatchThreeBoardComponent>();

// Swap at (2,3) and (2,4)
Board->SwapPieces(FIntPoint(2, 3), FIntPoint(2, 4));

// This triggers: ClearMatches() -> ApplyCascade() -> OnMatch broadcast
```

**Example (Signal Wiring):**
Connect a Switch to MatchThree board, pass swap coords as CustomFloats.

**Tags:** `UW.Puzzle.MatchThree.Active`, `UW.Puzzle.Cascade`

---

### UWGameplay/Puzzles/Stacking (Tetris)

10x20 falling blocks, 7-bag randomization, SRS rotation system (Tetris guideline).

**Key Classes:**
```cpp
class UWStackingGridComponent : public UActorComponent {
    static constexpr int32 Width = 10, Height = 20;
    
    UPROPERTY(BlueprintReadOnly) FUWStackingGrid Grid;
    UPROPERTY(BlueprintReadOnly) FUWTetromino CurrentPiece;
    UPROPERTY(BlueprintReadOnly) FUWTetromino HoldPiece;
    TArray<FUWTetromino> PreviewQueue;  // Next 3 pieces
    
    void MovePieceLeft();
    void MovePieceRight();
    void RotatePiece();
    void DropPiece();
    void HoldPiece();
    
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_Two(FOnStackingLineCleared, int32, NumLines, int32, Score);
    FOnStackingLineCleared OnLineCleared;
};

enum class ETetrominoShape {
    I, O, T, S, Z, J, L  // 7 standard Tetris pieces
};

USTRUCT()
struct FUWTetromino {
    ETetrominoShape Shape;
    int32 RotationState;  // 0-3 for SRS
    FIntPoint GridPosition;
};

class FUWTetromino7Bag {
    // Fisher-Yates shuffle of 7 pieces, refill when exhausted
    FUWTetromino DrawNext();
};
```

**SRS Rotation Table:**
- I-piece: 4 rotations (horizontal/vertical)
- O-piece: 1 rotation (square)
- Others: 4 rotations each
- Wall kicks on collision

**Signal Behavior:**
- **IN:** "MoveLeft", "MoveRight", "Rotate", "Drop", "Hold" (any trigger activates)
- **OUT:** "OnLineCleared" (score awarded), "OnGameOver" (stack height exceeded)

**Example (C++):**
```cpp
UWStackingGridComponent* Grid = MyPrimitive->FindComponentByClass<UWStackingGridComponent>();

// Player drops piece
Grid->DropPiece();

// Automatically locks after timeout, triggers line clear check
```

**Tags:** `UW.Puzzle.Stacking.Active`, `UW.Puzzle.LineCleared.Count`

**Design:** Full Tetris guideline compliance; line clear scoring: 1=40, 2=100, 3=300, 4=1200

---

### UWGameplay/AutoBattler — TFT-Style Autochess

8x8 board, unit placement, synergy calculator, economy shop, 10Hz fixed-step combat simulator.

**Key Classes:**
```cpp
class UWAutoBattlerSubsystem : public UWorldSubsystem {
    UPROPERTY() class UWAutoBattlerCombatSimulator* CombatSimulator;
    
    void PlaceUnit(int32 PlayerID, const FString& UnitID, FIntPoint GridPos);
    void RemoveUnit(int32 PlayerID, FIntPoint GridPos);
    
    void CalculateSynergies(int32 PlayerID);
    float GetSynergyBonus(const FString& SynergyTag);
    
    void StartCombat(int32 PlayerA, int32 PlayerB);
};

struct FUWAutoBattlerUnit {
    FString UnitID;
    int32 Tier;  // 1-5 stars
    TArray<FString> SynergyTags;  // Origin, Class
    int32 Health;
    TArray<FString> AbilityIDs;
};

struct FUWAutoBattlerShop {
    TArray<FString> AvailableUnits;
    int32 GoldCost;
    void Refresh();
};

class UWAutoBattlerCombatSimulator {
    // 10Hz fixed timestep
    void Tick(float FixedDeltaTime);
    void ProcessAbilities();
    void CalculateDamage();
};

class UWAutoBattlerBoardPrimitive : public AUWPrimitive {
    UPROPERTY() FIntPoint Dimensions;  // 8x8
    UPROPERTY() FUWAutoBattlerGame GameState;
};
```

**Synergy System:**
- **Origins:** Noxus, Demacia, Ionia, Bilgewater, Piltover, Zaun, etc. (6 unit bonus at 3/6 count)
- **Classes:** Warrior, Mage, Support, Ranger (bonus at 2/4/6 units)
- **Stacking:** Multiple synergies stack multiplicatively

**Economy Rules:**
- Start with 5 gold per round
- Interest: 1 gold per 10 gold (max 5)
- Losers bonus: +1 gold per consecutive loss (max 5)
- Winstreak bonus: +1 gold per consecutive win (max 3)

**Signal Behavior:**
- **IN:** "PhaseChanged" (CustomStrings.PhaseName: "Shop"/"Placement"/"Combat"/etc.)
- **OUT:** "OnUnitPlaced", "OnBattleResult" (CustomStrings.Winner: PlayerID)

**Example (C++):**
```cpp
UWAutoBattlerSubsystem* ABSys = GetGameInstance()->GetSubsystem<UWAutoBattlerSubsystem>();

// Player buys unit from shop
ABSys->PlaceUnit(PlayerID, "Lux", FIntPoint(3, 2));

// System auto-calculates synergies
ABSys->CalculateSynergies(PlayerID);
float MageBonus = ABSys->GetSynergyBonus("Mage");  // 1.1x damage if 4+ mages

// Start combat
ABSys->StartCombat(PlayerID, OpponentID);
// Combat runs 10Hz, auto-resolves in ~5 seconds
```

**Tags:** `UW.Gameplay.AutoBattler.Combat`, `UW.Gameplay.AutoBattler.Synergy`

**Persistence:** Saves roster, gold, bench state to UWSaveGame

---

### UWGameplay/Asymmetric — Hunter vs Survivors / Coop

Base classes for asymmetric multiplayer: one team has different goals/abilities than others.

**Key Classes:**
```cpp
class AUWAsymmetricGameMode : public AGameModeBase {
    virtual void BeginPlay();
    virtual void HandleMatchHasStarted();
};

class AUWHunterVsSurvivorsGameMode : public AUWAsymmetricGameMode {
    // Hunters: 1-2 players, high damage, limited lives
    // Survivors: 3-4 players, must escape or survive timer
    int32 NumHunters;
    float SurvivorEscapeDistance;
    float TimeLimitSeconds;
};

class AUWAsymmetricCoopGameMode : public AUWAsymmetricGameMode {
    // All players cooperate against AI waves/objectives
    // But with asymmetric roles: Tank, DPS, Support, Controller
};

class AUWAsymmetricGameState : public AGameState {
    UPROPERTY(Replicated) TArray<int32> HunterPlayerIDs;
    UPROPERTY(Replicated) TArray<int32> SurvivorPlayerIDs;
    UPROPERTY(Replicated) float TimeRemaining;
};
```

**Example (C++):**
```cpp
AUWHunterVsSurvivorsGameMode* Mode = Cast<AUWHunterVsSurvivorsGameMode>(GetWorld()->GetAuthGameMode());
if (IsLocallyControlled() && Mode->IsPlayerASurvivor(GetPlayerState())) {
    // Show escape objective
    ShowObjectiveMarker(Mode->SurvivorEscapeDistance);
}
```

**Tags:** `UW.Gameplay.Asymmetric.Hunter`, `UW.Gameplay.Asymmetric.Survivor`, `UW.Gameplay.Asymmetric.Coop`

**Replication:** Game state replicates team assignments and match progress

---

### UWGameplay/FogOfWar — Per-Team Visibility

Shared R8 texture (one byte per cell = visibility level) updated every 0.1s.

**Key Classes:**
```cpp
class UWFogOfWarSubsystem : public UWorldSubsystem {
    static constexpr int32 GridSize = 256;  // 256x256 texture, 1 byte per cell
    
    UPROPERTY() class UTexture2D* FogOfWarTexture[MaxTeams];
    
    void RevealArea(int32 TeamID, FVector Location, float Radius);
    void HideArea(int32 TeamID, FVector Location, float Radius);
    
    EUWVisibilityLevel GetVisibility(int32 TeamID, FVector Location);
};

enum class EUWVisibilityLevel : uint8 {
    Unexplored = 0,  // Black
    Explored = 64,   // Dark gray
    Visible = 255    // White
};

class UWFogRevealerComponent : public UActorComponent {
    UPROPERTY(EditAnywhere) float RevealRadius;
    UPROPERTY(EditAnywhere) int32 TeamID;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
};
```

**Update Frequency:** 10 Hz (every 0.1s)

**Visibility Rules:**
- **Unexplored (0):** Never seen by team
- **Explored (64):** Was visible, now not
- **Visible (255):** Current LOS from any unit

**Example (C++):**
```cpp
UWFogOfWarSubsystem* FOW = GetGameInstance()->GetSubsystem<UWFogOfWarSubsystem>();

// Check if enemy is visible
EUWVisibilityLevel Vis = FOW->GetVisibility(MyTeamID, EnemyLocation);
if (Vis == EUWVisibilityLevel::Visible) {
    // Draw to HUD
}

// Attach revealer to scout unit
UWFogRevealerComponent* Revealer = NewObject<UWFogRevealerComponent>(Scout);
Revealer->RevealRadius = 1500.0f;
Revealer->TeamID = MyTeamID;
Revealer->RegisterComponent();
```

**Tags:** `UW.Gameplay.FogOfWar.Visible`, `UW.Gameplay.FogOfWar.Explored`

**Performance:** Texture updates are async (queue-based), renders efficiently on GPU

---

### UWGameplay/TimeRewind — Ring Buffer Snapshots & World Freeze

Ring buffer of actor snapshots (transform + state) at 10 Hz, triggered rewind to any past frame + world time freeze.

**Key Classes:**
```cpp
struct FUWActorSnapshot {
    FTransform Transform;
    FVector Velocity;
    TMap<FString, FString> PropertyValues;
    uint64 FrameNumber;
};

class UWTimeRewindComponent : public UActorComponent {
    static constexpr int32 MaxSnapshots = 300;  // 30 seconds at 10 Hz
    
    TDoubleLinkedList<FUWActorSnapshot> SnapshotBuffer;
    
    void RecordSnapshot();
    void Rewind(uint64 TargetFrameNumber);
};

class UWTimeRewindSubsystem : public UWorldSubsystem {
    void TriggerRewind(FVector CenterLocation, float Radius, uint64 TargetFrame);
    void FreezeWorld(float Duration);
    void ResumeWorld();
    
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_One(FOnRewindStarted, float, Radius);
    FOnRewindStarted OnRewindStarted;
};

class UWTimeRewindPrimitive : public AUWPrimitive {
    UPROPERTY(EditAnywhere) float RewindRadius;
    UPROPERTY(EditAnywhere) float WorldFreezeDuration;
};
```

**Rewind Behavior:**
1. Player triggers primitive
2. All actors within radius are rewound to N frames ago
3. World time freezes for N seconds
4. Players can interact during freeze
5. Snap back to present

**Signal Behavior:**
- **IN:** "Trigger", "Stop", "Arm", "Disarm"
- **OUT:** "OnRewindStarted", "OnRewindEnded", "OnTimeResumed"

**Example (C++):**
```cpp
UWTimeRewindSubsystem* Rewind = GetGameInstance()->GetSubsystem<UWTimeRewindSubsystem>();

// Rewind 50 frames (~5 seconds) in 2000cm radius
Rewind->TriggerRewind(PlayerLocation, 2000.0f, GetWorld()->GetFrameNumber() - 50);

// Freeze world for 3 seconds while puzzle is solved
Rewind->FreezeWorld(3.0f);
```

**Tags:** `UW.Gameplay.TimeRewind.Active`, `UW.Gameplay.TimeFreeze`

**Constraint:** Max 30 seconds of rewind (300 snapshots); older frames are discarded

---

### UWSocial/Affinity — NPC Relationship Meter

Per-player affinity meter for each NPC, 5 brackets (Stranger→Lover), branching dialogue.

**Key Classes:**
```cpp
enum class EUWAffinityBracket : uint8 {
    Stranger = 0,   // 0-20
    Acquaintance = 1,   // 20-40
    Friend = 2,     // 40-60
    Ally = 3,       // 60-80
    Trusted = 4,    // 80-100
    Lover = 5       // 100+
};

class UWAffinityComponent : public UActorComponent {
    UPROPERTY(SaveGame) TMap<int32, float> PlayerAffinities;  // PlayerID -> Value [0, 120]
    UPROPERTY(EditAnywhere) float BaseAffinity;
    UPROPERTY(EditAnywhere) float PositiveEventDelta;
    UPROPERTY(EditAnywhere) float NegativeEventDelta;
    
    void AddAffinity(int32 PlayerID, float Delta);
    EUWAffinityBracket GetBracket(int32 PlayerID);
    void GetDialogueOptions(int32 PlayerID, TArray<FString>& OutOptions);
    
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_Two(FOnAffinityChanged, int32, PlayerID, EUWAffinityBracket, NewBracket);
    FOnAffinityChanged OnBracketChanged;
};

USTRUCT()
struct FUWGiftItem : public UDataAsset {
    UPROPERTY(EditAnywhere) FString ItemID;
    UPROPERTY(EditAnywhere) float AffinityBoost;
    UPROPERTY(EditAnywhere) EUWAffinityBracket MinBracketToGift;
};
```

**Affinity Gains:**
- Quest completion: +5
- Gift giving: +10 to +25 (depends on item rarity)
- Dialogue option selection: +1 to +3
- Combat alongside: +0.5 per enemy defeated
- Negative events (betrayal, mission failure): -5 to -15

**Dialogue Branching:**
At Stranger level: 3 generic options
At Friend level: 5 options (personal story unlocks)
At Lover level: 8 options (romance tree available)

**Example (C++):**
```cpp
UWAffinityComponent* NPC_Affinity = NPCActor->FindComponentByClass<UWAffinityComponent>();

// Give gift
NPC_Affinity->AddAffinity(PlayerID, 15.0f);

// Check bracket
EUWAffinityBracket Bracket = NPC_Affinity->GetBracket(PlayerID);
if (Bracket == EUWAffinityBracket::Lover) {
    // Show romance dialogue tree
}
```

**Tags:** `UW.Social.Affinity.Stranger`, `UW.Social.Affinity.Lover`

**Persistence:** Saves to UWSaveGame (per player + NPC)

---

### UWInventory/Cooking — Recipe-Based Crafting

Cooking stations with recipe library, ingredient validation, heat tags.

**Key Classes:**
```cpp
UENUM()
enum class EUWHeatLevel : uint8 {
    Raw, Warm, Hot, VeryHot, Seared
};

USTRUCT()
struct FUWCookingRecipe : public FTableRowBase {
    UPROPERTY(EditAnywhere) FString RecipeID;
    UPROPERTY(EditAnywhere) TArray<FString> RequiredIngredients;
    UPROPERTY(EditAnywhere) TMap<FString, EUWHeatLevel> IngredientHeatLevels;
    UPROPERTY(EditAnywhere) float CookTimeSeconds;
    UPROPERTY(EditAnywhere) FString ResultItemID;
    UPROPERTY(EditAnywhere) int32 ResultQuantity;
    UPROPERTY(EditAnywhere) float HealthRestored;
    UPROPERTY(EditAnywhere) float BuffDuration;
};

class UWCookingRecipeLibrary : public UPrimaryDataAsset {
    UPROPERTY(EditAnywhere, DataTable) class UDataTable* Recipes;
    FUWCookingRecipe* GetRecipe(const FString& RecipeID);
    TArray<FUWCookingRecipe*> GetAvailableRecipes(const TArray<FString>& InventoryItems);
};

class UWCookingStationPrimitive : public AUWPrimitive {
    UPROPERTY(EditAnywhere) class UWCookingRecipeLibrary* RecipeLibrary;
    
    void InsertIngredient(const FString& ItemID);
    void SetHeatLevel(EUWHeatLevel Level);
    void StartCooking();
    void CancelCooking();
    
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_One(FOnCooked, const FString&, ResultItemID);
    FOnCooked OnCooked;
};
```

**Heat System:**
- Raw: Ingredients added, no heat
- Warm: Gentle temperature
- Hot: Medium heat, reduces buff duration if overcooked
- VeryHot: High heat, risk of burning
- Seared: Charred surface, locked result (can't change)

**Example (C++):**
```cpp
UWCookingStationPrimitive* Station = MyPrimitive;

// Add ingredients
Station->InsertIngredient("Mushroom");
Station->InsertIngredient("Meat");
Station->InsertIngredient("Herb");

// Set heat to Hot
Station->SetHeatLevel(EUWHeatLevel::Hot);

// Start cooking (20 seconds)
Station->StartCooking();
// OnCooked fires with "StewOfVitality"
```

**Signal Behavior:**
- **IN:** "Insert" (CustomStrings.ItemID)
- **OUT:** "OnCooked" (CustomStrings.ResultItemID), "OnBurned", "OnRecipeUnlocked"

**Tags:** `UW.Inventory.Cooking.Active`, `UW.Inventory.Cooking.Result`

**Persistence:** Recipes learned are saved to UWSaveGame

---

### UWProgression/TechTree — Research with DAG

Directed acyclic graph of research nodes with prerequisites, Kahn topological sort, timer-based unlock.

**Key Classes:**
```cpp
USTRUCT()
struct FUWTechNode {
    UPROPERTY(EditAnywhere) FString NodeID;
    UPROPERTY(EditAnywhere) FText NodeName;
    UPROPERTY(EditAnywhere) TArray<FString> PrerequisiteNodeIDs;
    UPROPERTY(EditAnywhere) float ResearchTimeSeconds;
    UPROPERTY(EditAnywhere) int32 Cost;
    UPROPERTY(EditAnywhere) TArray<FString> UnlocksAbilityIDs;
};

class UWTechTreeAsset : public UDataAsset {
    UPROPERTY(EditAnywhere) TArray<FUWTechNode> Nodes;
    
    void ValidateDAG();  // DFS cycle detection
    TArray<FString> GetTopologicalOrder();  // Kahn's algorithm
    bool IsCyclic();
};

class UWTechTreeSubsystem : public UWorldSubsystem {
    UPROPERTY(SaveGame) TMap<FString, float> ResearchProgress;  // NodeID -> TimeLeft
    
    void StartResearch(const FString& NodeID);
    void CancelResearch(const FString& NodeID);
    bool CanStartResearch(const FString& NodeID);  // All prereqs completed?
    EUWResearchState GetState(const FString& NodeID);
    
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_One(FOnResearchCompleted, const FString&, NodeID);
    FOnResearchCompleted OnResearchCompleted;
};

class UWTechTreeUIComponent : public UUserWidget {
    UPROPERTY() class UWTechTreeSubsystem* TechTreeSys;
    void DrawGraph();  // Render DAG with unlock status
};
```

**Research States:**
- Locked (prereq not met)
- Available (can start)
- InProgress (timer running)
- Completed (unlocked)

**Example (C++):**
```cpp
UWTechTreeSubsystem* TechTree = GetGameInstance()->GetSubsystem<UWTechTreeSubsystem>();

// Start research on "RangedAttack" (prereq: "BasicCombat" + 25 gold)
if (TechTree->CanStartResearch("RangedAttack")) {
    TechTree->StartResearch("RangedAttack");
}

// Listen for completion
TechTree->OnResearchCompleted.AddDynamic(this, &AMyClass::OnTechUnlocked);
```

**Signal Behavior:**
- **IN:** "UnlockResearch" (CustomStrings.ResearchID, ignores timer)
- **OUT:** "OnResearchCompleted", "OnPrereqMet"

**Tags:** `UW.Progression.TechTree.InProgress`, `UW.Progression.TechTree.Completed`

**Constraints:**
- Max 256 nodes per tree
- Max 8 prerequisites per node
- Cycle detection prevents feedback loops

---

### UWGameplay/Flight — 6DoF Movement

Six-degrees-of-freedom flight for ships/spacecraft, three control modes, autopilot assistant.

**Key Classes:**
```cpp
enum class EUWFlightMode : uint8 {
    Atmospheric,    // Gravity, drag, lift, pitch/roll/yaw
    Space,          // No gravity, linear thrust, rotation
    Hover           // Localized anti-gravity, hovers at altitude
};

class UWFlightComponent : public UMovementComponent {
    UPROPERTY(EditAnywhere) EUWFlightMode FlightMode;
    
    UPROPERTY(EditAnywhere) float MaxSpeed;
    UPROPERTY(EditAnywhere) float Acceleration;
    UPROPERTY(EditAnywhere) float RotationSpeed;
    UPROPERTY(EditAnywhere) float PitchUpDownAxis;
    UPROPERTY(EditAnywhere) float RollLeftRightAxis;
    UPROPERTY(EditAnywhere) float YawAxis;
    
    void SetInput(float ThrottleInput, float PitchInput, float RollInput, float YawInput);
};

class AUWFlightPawnBase : public APawn {
    UPROPERTY(VisibleAnywhere) class UWFlightComponent* FlightComponent;
    UPROPERTY(VisibleAnywhere) class USpringArmComponent* CameraBoom;
    UPROPERTY(VisibleAnywhere) class UCameraComponent* FollowCamera;
};

class UWFlightAssistantSubsystem : public UWorldSubsystem {
    void SetAutopilotTarget(AUWFlightPawnBase* Pawn, FVector TargetLocation);
    void DisableAutopilot(AUWFlightPawnBase* Pawn);
    bool IsAutopilotActive(AUWFlightPawnBase* Pawn);
};
```

**Flight Modes:**

| Mode | Gravity | Drag | Lift | Use Case |
|------|---------|------|------|----------|
| Atmospheric | Yes | Yes | Yes | Airplanes, helicopters |
| Space | No | No | No | Spaceships, zero-G |
| Hover | No (anti-gravity) | Medium | Yes | VTOL craft |

**Autopilot Logic:**
1. Calculate vector to target
2. Align pitch/roll toward target
3. Apply throttle smoothly (0.3s ramp)
4. Hold altitude in Hover mode
5. Trigger arrival event when within 500cm

**Example (C++):**
```cpp
AUWFlightPawnBase* Shuttle = Cast<AUWFlightPawnBase>(PlayerPawn);
Shuttle->FlightComponent->SetFlightMode(EUWFlightMode::Atmospheric);

// Manual control via input
Shuttle->FlightComponent->SetInput(ThrottleAxis, PitchAxis, RollAxis, YawAxis);

// Autopilot to destination
UWFlightAssistantSubsystem* FlightAssistant = GetGameInstance()->GetSubsystem<UWFlightAssistantSubsystem>();
FlightAssistant->SetAutopilotTarget(Shuttle, FVector(10000, 5000, 2000));
```

**Tags:** `UW.Gameplay.Flight.Atmospheric`, `UW.Gameplay.Flight.SpaceMode`, `UW.Gameplay.Flight.Autopilot`

**Constraint:** Atmospheric flight limited to Z < 5000 (sky boundary)

---

## Integration Points

### With Inventory System

Cooking results go to inventory. Tech Tree unlocks new item types. Affinity unlocks vendor dialogue.

### With Save System

All persistent data (Incremental values, Tech Tree progress, Affinity meters, Recipe library) serialized via `UWSaveGame`.

```cpp
void UCookingComponent::SaveData(FUWSaveGameData& SaveData) {
    SaveData.CookingRecipesLearned = LearnedRecipes;
}
```

### With Signal System

Primitives broadcast signals. Other primitives listen:
- MatchThree board → Counter → Door
- TimeRewind primitive → Logic gate → Spawner
- Tech Tree completion → Chest unlock

### With Lua API

```lua
-- Spawn cooking station
local station = uw.spawn("/Script/UWInventory.UWCookingStationPrimitive", 100, 0, 50)

-- Generate quest
local quest = uw.generate_quest("Gather", 2)

-- Check tech tree
local completed = uw.query_tech_tree("RangedAttack")
```

---

## Tag Namespace Reference

New tags added for each module:

- `UW.AI.Crowd.*` — Unit selection, formation state
- `UW.AI.BehaviorTree.*` — Tree state, node status
- `UW.Progression.Incremental.*` — Generator active, prestige unlocked
- `UW.Progression.QuestGen.*` — Generated quest type, status
- `UW.Progression.TechTree.*` — Research in-progress, completed
- `UW.Puzzle.MatchThree.*` — Board active, cascade
- `UW.Puzzle.Stacking.*` — Line cleared, game over
- `UW.Gameplay.AutoBattler.*` — Combat active, synergy bonus
- `UW.Gameplay.Asymmetric.*` — Team assignment
- `UW.Gameplay.FogOfWar.*` — Visibility level
- `UW.Gameplay.TimeRewind.*` — Active, frozen
- `UW.Gameplay.Flight.*` — Flight mode, autopilot
- `UW.Vehicle.Drifting` — Drift state active
- `UW.Inventory.Cooking.*` — Station active, recipe unlocked
- `UW.Social.Affinity.*` — Bracket level

---

## Quick Setup Checklist

- [ ] Enable UEWorldsCore plugin in .uproject
- [ ] Load map with game mode
- [ ] Drag primitives into level
- [ ] Configure primitive properties (SwitchType, DoorType, etc.)
- [ ] Wire signals: Connect() API or HTTP /api/connect
- [ ] Place genre-specific primitives (MatchThree, AutoBattler, etc.)
- [ ] Test in PIE
- [ ] Check console for signals broadcast

## Common Patterns

**Puzzle Lock:**
SequenceLock ← [Switch1, Switch2, Switch3] → Door (all three must activate in order)

**Wave Spawner:**
GameTimer (30s) → Spawner (spawn 5 enemies per trigger) → Counter (kill tracking)

**Economic Goal:**
ClickerComponent → Incremental subsystem → UI shop update → purchases unlock Tech Tree

**Flight Tutorial:**
FlightAssistant autopilot to checkpoint → OnArrival signal → next checkpoint target

