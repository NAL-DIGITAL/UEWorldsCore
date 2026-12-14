// Copyright NALWorlds Team. All Rights Reserved.

#include "AutoBattler/UWAutoBattlerSubsystem.h"
#include "AutoBattler/UWAutoBattlerCombatSimulator.h"
#include "Engine/World.h"

void UUWAutoBattlerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    CurrentRound = 0;
    CurrentPhase = EUWAutoBattlerPhase::Preparation;
    Units.Reset();
    Synergies.Reset();
    PlayerStates.Reset();
}

void UUWAutoBattlerSubsystem::Deinitialize()
{
    PlayerStates.Reset();
    Units.Reset();
    Synergies.Reset();
    Simulator = nullptr;
    Super::Deinitialize();
}

// =====================================================================================
// Registration
// =====================================================================================

void UUWAutoBattlerSubsystem::RegisterUnit(const FUWAutoBattlerUnitData& UnitData)
{
    if (UnitData.UnitID.IsNone())
    {
        return;
    }
    Units.Add(UnitData.UnitID, UnitData);
}

void UUWAutoBattlerSubsystem::RegisterSynergy(const FUWAutoBattlerSynergy& Synergy)
{
    if (Synergy.SynergyID.IsNone())
    {
        return;
    }

    // Replace if exists (idempotent)
    for (FUWAutoBattlerSynergy& Existing : Synergies)
    {
        if (Existing.SynergyID == Synergy.SynergyID)
        {
            Existing = Synergy;
            return;
        }
    }
    Synergies.Add(Synergy);
}

const FUWAutoBattlerUnitData* UUWAutoBattlerSubsystem::FindUnitData(FName UnitID) const
{
    return Units.Find(UnitID);
}

TArray<FName> UUWAutoBattlerSubsystem::GetAllUnitIDs() const
{
    TArray<FName> Out;
    Units.GenerateKeyArray(Out);
    return Out;
}

// =====================================================================================
// Players
// =====================================================================================

void UUWAutoBattlerSubsystem::RegisterPlayer(int32 PlayerID)
{
    FUWAutoBattlerPlayerState& State = PlayerStates.FindOrAdd(PlayerID);
    State = FUWAutoBattlerPlayerState();    // reset
    State.Gold = StartingGold;
    State.HP = StartingHP;
    State.Level = 1;
    State.bEliminated = false;
    RollShopForPlayer(PlayerID);
}

const FUWAutoBattlerPlayerState* UUWAutoBattlerSubsystem::GetPlayerState(int32 PlayerID) const
{
    return PlayerStates.Find(PlayerID);
}

TArray<int32> UUWAutoBattlerSubsystem::GetAllPlayerIDs() const
{
    TArray<int32> Out;
    PlayerStates.GenerateKeyArray(Out);
    return Out;
}

int32 UUWAutoBattlerSubsystem::GetAlivePlayerCount() const
{
    int32 N = 0;
    for (const TPair<int32, FUWAutoBattlerPlayerState>& KV : PlayerStates)
    {
        if (!KV.Value.bEliminated)
        {
            ++N;
        }
    }
    return N;
}

// =====================================================================================
// Phase Flow
// =====================================================================================

void UUWAutoBattlerSubsystem::StartRound()
{
    ++CurrentRound;

    // Income + shop refresh for surviving players
    for (TPair<int32, FUWAutoBattlerPlayerState>& KV : PlayerStates)
    {
        FUWAutoBattlerPlayerState& State = KV.Value;
        if (State.bEliminated)
        {
            continue;
        }
        // Round 1 has no income paid (players start with StartingGold).
        if (CurrentRound > 1)
        {
            State.Gold += GoldIncome(KV.Key);
        }
        RollShopForPlayer(KV.Key);
    }

    TransitionPhase(EUWAutoBattlerPhase::Preparation);
    OnRoundStarted.Broadcast(CurrentRound);
}

void UUWAutoBattlerSubsystem::StartCombat()
{
    TransitionPhase(EUWAutoBattlerPhase::Combat);

    TArray<TPair<int32, int32>> Pairs;
    PairPlayersForCombat(Pairs);

    UUWAutoBattlerCombatSimulator* Sim = GetOrCreateSimulator();
    if (!Sim)
    {
        return;
    }

    for (const TPair<int32, int32>& Pair : Pairs)
    {
        FUWAutoBattlerPlayerState* P1 = PlayerStates.Find(Pair.Key);
        FUWAutoBattlerPlayerState* P2 = PlayerStates.Find(Pair.Value);
        if (!P1 || !P2)
        {
            continue;
        }

        OnCombatStarted.Broadcast(Pair.Key, Pair.Value);

        const TMap<FName, int32> Syn1 = CalculateSynergyTier(*P1);
        const TMap<FName, int32> Syn2 = (Pair.Key == Pair.Value)
            ? Syn1  // mirror match
            : CalculateSynergyTier(*P2);

        // Draw each battle's seed from the match stream. This is what makes a
        // whole match reproducible rather than just a single battle.
        Sim->SetSeed(MatchRng.RandHelper(MAX_int32));

        int32 Damage = 0;
        int32 WinnerIdx = -1;
        Sim->SimulateBattle(P1->Board, P2->Board, Synergies, Syn1, Syn2, CurrentRound, Damage, WinnerIdx);

        // Apply round result. Mirror matches skip damage / streak adjustments.
        if (Pair.Key != Pair.Value)
        {
            if (WinnerIdx == 0)
            {
                ++P1->Wins;
                ++P2->Losses;
                P1->Streak = (P1->Streak >= 0) ? P1->Streak + 1 : 1;
                P2->Streak = (P2->Streak <= 0) ? P2->Streak - 1 : -1;
                P2->HP = FMath::Max(0, P2->HP - Damage);
            }
            else if (WinnerIdx == 1)
            {
                ++P2->Wins;
                ++P1->Losses;
                P2->Streak = (P2->Streak >= 0) ? P2->Streak + 1 : 1;
                P1->Streak = (P1->Streak <= 0) ? P1->Streak - 1 : -1;
                P1->HP = FMath::Max(0, P1->HP - Damage);
            }
            else
            {
                // Tie: both lose some HP (half damage).
                const int32 HalfDmg = FMath::Max(BaseLossDamage, Damage / 2);
                P1->HP = FMath::Max(0, P1->HP - HalfDmg);
                P2->HP = FMath::Max(0, P2->HP - HalfDmg);
            }
        }
    }
}

void UUWAutoBattlerSubsystem::EndRound()
{
    TransitionPhase(EUWAutoBattlerPhase::RoundEnd);

    // Mark eliminations
    for (TPair<int32, FUWAutoBattlerPlayerState>& KV : PlayerStates)
    {
        FUWAutoBattlerPlayerState& State = KV.Value;
        if (!State.bEliminated && State.HP <= 0)
        {
            State.bEliminated = true;
            OnPlayerEliminated.Broadcast(KV.Key);
        }
    }

    // Win check
    const int32 Alive = GetAlivePlayerCount();
    if (Alive <= 1)
    {
        int32 Winner = -1;
        for (const TPair<int32, FUWAutoBattlerPlayerState>& KV : PlayerStates)
        {
            if (!KV.Value.bEliminated)
            {
                Winner = KV.Key;
                break;
            }
        }
        OnGameEnded.Broadcast(Winner);
        // After game ended we DO NOT auto-start a new round; caller decides.
    }
}

void UUWAutoBattlerSubsystem::TransitionPhase(EUWAutoBattlerPhase NewPhase)
{
    if (CurrentPhase == NewPhase)
    {
        // Still notify — some subscribers care about repeated phase entry (e.g. UI).
    }
    CurrentPhase = NewPhase;
    OnPhaseChanged.Broadcast(CurrentRound, NewPhase);
}

// =====================================================================================
// Player Actions
// =====================================================================================

bool UUWAutoBattlerSubsystem::PlaceUnit(int32 PlayerID, int32 BenchIdx, FIntPoint BoardPos)
{
    FUWAutoBattlerPlayerState* State = PlayerStates.Find(PlayerID);
    if (!State || State->bEliminated)
    {
        return false;
    }
    if (CurrentPhase != EUWAutoBattlerPhase::Preparation)
    {
        return false;
    }
    if (!State->Bench.IsValidIndex(BenchIdx))
    {
        return false;
    }

    const int32 Capacity = GetBoardCapacityForLevel(State->Level);
    if (State->Board.Num() >= Capacity)
    {
        return false;
    }

    // Reject cells already occupied by another board unit
    for (const FUWAutoBattlerUnitInstance& U : State->Board)
    {
        if (U.BoardPos == BoardPos)
        {
            return false;
        }
    }

    FUWAutoBattlerUnitInstance Inst = State->Bench[BenchIdx];
    Inst.BoardPos = BoardPos;
    State->Bench.RemoveAt(BenchIdx);
    State->Board.Add(Inst);
    return true;
}

bool UUWAutoBattlerSubsystem::SellUnit(int32 PlayerID, int32 BenchIdx)
{
    FUWAutoBattlerPlayerState* State = PlayerStates.Find(PlayerID);
    if (!State || State->bEliminated)
    {
        return false;
    }
    if (!State->Bench.IsValidIndex(BenchIdx))
    {
        return false;
    }

    const FUWAutoBattlerUnitInstance& Inst = State->Bench[BenchIdx];
    if (const FUWAutoBattlerUnitData* Data = FindUnitData(Inst.UnitID))
    {
        // Refund full cost for star-1 units, full cost*star - 1 for upgraded
        // (classic autochess penalty for breaking up a 3-star unit).
        const int32 Refund = (Inst.StarLevel == 1)
            ? Data->Cost
            : FMath::Max(1, Data->Cost * Inst.StarLevel - 1);
        State->Gold += Refund;
    }

    State->Bench.RemoveAt(BenchIdx);
    return true;
}

bool UUWAutoBattlerSubsystem::BuyUnit(int32 PlayerID, int32 ShopIdx)
{
    FUWAutoBattlerPlayerState* State = PlayerStates.Find(PlayerID);
    if (!State || State->bEliminated)
    {
        return false;
    }
    if (!State->Shop.AvailableUnits.IsValidIndex(ShopIdx))
    {
        return false;
    }
    if (State->Bench.Num() >= BenchCapacity)
    {
        return false;
    }

    const FName UnitID = State->Shop.AvailableUnits[ShopIdx];
    const FUWAutoBattlerUnitData* Data = FindUnitData(UnitID);
    if (!Data)
    {
        return false;
    }
    if (State->Gold < Data->Cost)
    {
        return false;
    }

    State->Gold -= Data->Cost;

    FUWAutoBattlerUnitInstance NewInst;
    NewInst.UnitID = UnitID;
    NewInst.StarLevel = 1;
    NewInst.BoardPos = FIntPoint(-1, -1);
    NewInst.CurrentHP = Data->MaxHP;
    NewInst.Mana = 0.0f;
    NewInst.bAlive = true;
    State->Bench.Add(NewInst);

    // Remove from shop so the same offer can't be double-bought.
    State->Shop.AvailableUnits[ShopIdx] = NAME_None;

    TryAutoMergeForPlayer(PlayerID, UnitID);
    return true;
}

bool UUWAutoBattlerSubsystem::RefreshShop(int32 PlayerID, bool bFree)
{
    FUWAutoBattlerPlayerState* State = PlayerStates.Find(PlayerID);
    if (!State || State->bEliminated)
    {
        return false;
    }
    if (!bFree)
    {
        if (State->Gold < ShopRefreshCost)
        {
            return false;
        }
        State->Gold -= ShopRefreshCost;
    }
    RollShopForPlayer(PlayerID);
    return true;
}

bool UUWAutoBattlerSubsystem::LevelUp(int32 PlayerID)
{
    FUWAutoBattlerPlayerState* State = PlayerStates.Find(PlayerID);
    if (!State || State->bEliminated)
    {
        return false;
    }
    if (State->Level >= 9)
    {
        return false;
    }
    if (State->Gold < LevelUpCost)
    {
        return false;
    }
    State->Gold -= LevelUpCost;
    ++State->Level;
    return true;
}

// =====================================================================================
// Synergy math
// =====================================================================================

TMap<FName, int32> UUWAutoBattlerSubsystem::CalculateSynergyTier(const FUWAutoBattlerPlayerState& PlayerState) const
{
    // Count distinct unit IDs per synergy (don't double-count duplicates of the
    // same UnitID — that's a star-up, not a synergy boost). Classic autochess rule.
    TMap<FName, TSet<FName>> SynergyToUniqueUnits;
    for (const FUWAutoBattlerUnitInstance& Inst : PlayerState.Board)
    {
        if (const FUWAutoBattlerUnitData* Data = FindUnitData(Inst.UnitID))
        {
            for (const FName& SynID : Data->Synergies)
            {
                SynergyToUniqueUnits.FindOrAdd(SynID).Add(Inst.UnitID);
            }
        }
    }

    TMap<FName, int32> Result;
    for (const FUWAutoBattlerSynergy& Synergy : Synergies)
    {
        int32 Tier = 0;
        if (const TSet<FName>* Set = SynergyToUniqueUnits.Find(Synergy.SynergyID))
        {
            const int32 Count = Set->Num();
            for (int32 i = 0; i < Synergy.Thresholds.Num(); ++i)
            {
                if (Count >= Synergy.Thresholds[i])
                {
                    Tier = i + 1;
                }
            }
        }
        if (Tier > 0)
        {
            Result.Add(Synergy.SynergyID, Tier);
        }
    }
    return Result;
}

// =====================================================================================
// Economy
// =====================================================================================

int32 UUWAutoBattlerSubsystem::GoldIncome(int32 PlayerID) const
{
    const FUWAutoBattlerPlayerState* State = PlayerStates.Find(PlayerID);
    if (!State || State->bEliminated)
    {
        return 0;
    }

    constexpr int32 BaseIncome = 5;

    // Interest: 1 gold per 10 banked, capped at 5 (TFT-style).
    const int32 Interest = FMath::Min(5, State->Gold / 10);

    // Streak bonus: TFT-style — abs(streak) buckets {2,3,4,5+} → {1,2,3}.
    const int32 AbsStreak = FMath::Abs(State->Streak);
    int32 StreakBonus = 0;
    if (AbsStreak >= 5)       StreakBonus = 3;
    else if (AbsStreak >= 4)  StreakBonus = 2;
    else if (AbsStreak >= 2)  StreakBonus = 1;

    // Tiny win-bonus stacked on a win streak so winners snowball slightly.
    const int32 WinBonus = (State->Streak > 0) ? 1 : 0;

    return BaseIncome + Interest + StreakBonus + WinBonus;
}

// =====================================================================================
// Helpers
// =====================================================================================

void UUWAutoBattlerSubsystem::RollShopForPlayer(int32 PlayerID)
{
    FUWAutoBattlerPlayerState* State = PlayerStates.Find(PlayerID);
    if (!State)
    {
        return;
    }

    State->Shop.AvailableUnits.Reset();
    if (Units.Num() == 0)
    {
        return;
    }

    // Higher level → higher chance of high tier. Approx odds table:
    // Lvl 1: T1 100%
    // Lvl 3: T1 70%, T2 30%
    // Lvl 5: T1 35%, T2 35%, T3 25%, T4 5%
    // Lvl 7: T1 18%, T2 30%, T3 30%, T4 20%, T5 2%
    // Lvl 9: T1 10%, T2 15%, T3 30%, T4 30%, T5 15%
    auto TierForLevel = [this, Level = State->Level]() -> int32
    {
        const float Roll = MatchRng.FRand();
        // Coarse buckets — good enough for prototyping; designers tune as a data table later.
        if (Level <= 2) { return 1; }
        if (Level <= 4) { return (Roll < 0.7f) ? 1 : 2; }
        if (Level <= 6) { return (Roll < 0.35f) ? 1 : ((Roll < 0.7f) ? 2 : ((Roll < 0.95f) ? 3 : 4)); }
        if (Level <= 8) { return (Roll < 0.18f) ? 1 : ((Roll < 0.48f) ? 2 : ((Roll < 0.78f) ? 3 : ((Roll < 0.98f) ? 4 : 5))); }
        return (Roll < 0.10f) ? 1 : ((Roll < 0.25f) ? 2 : ((Roll < 0.55f) ? 3 : ((Roll < 0.85f) ? 4 : 5)));
    };

    // Bucket units by tier once.
    TMap<int32, TArray<FName>> ByTier;
    for (const TPair<FName, FUWAutoBattlerUnitData>& KV : Units)
    {
        ByTier.FindOrAdd(KV.Value.Tier).Add(KV.Key);
    }
    // Units is a TMap, so its iteration order is a function of hashing and
    // insertion, not of the data. Sorting each bucket is what turns "same seed"
    // into "same shop" across processes -- without it the seed reproduces only
    // the indices drawn, not the units they land on.
    for (TPair<int32, TArray<FName>>& Bucket : ByTier)
    {
        Bucket.Value.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
    }

    State->Shop.AvailableUnits.Reserve(ShopSize);
    for (int32 i = 0; i < ShopSize; ++i)
    {
        int32 Tier = TierForLevel();
        // Fall back to lower tiers if requested tier has no units.
        for (int32 T = Tier; T >= 1; --T)
        {
            if (const TArray<FName>* Bucket = ByTier.Find(T))
            {
                if (Bucket->Num() > 0)
                {
                    const int32 Idx = MatchRng.RandRange(0, Bucket->Num() - 1);
                    State->Shop.AvailableUnits.Add((*Bucket)[Idx]);
                    Tier = -1; // signal we found one
                    break;
                }
            }
        }
        if (Tier != -1)
        {
            // No units at all — fill with NAME_None to keep array sized.
            State->Shop.AvailableUnits.Add(NAME_None);
        }
    }
}

void UUWAutoBattlerSubsystem::SetMatchSeed(int32 InSeed)
{
    MatchSeed = InSeed;
    MatchRng.Initialize(InSeed);
    if (Simulator)
    {
        // Keep an already-created simulator in step with the rewound match.
        Simulator->SetSeed(MatchRng.RandHelper(MAX_int32));
    }
}

UUWAutoBattlerCombatSimulator* UUWAutoBattlerSubsystem::GetOrCreateSimulator()
{
    if (Simulator)
    {
        return Simulator;
    }
    UClass* ClassToUse = SimulatorClass
        ? SimulatorClass.Get()
        : UUWAutoBattlerCombatSimulator::StaticClass();
    if (!ClassToUse)
    {
        ClassToUse = UUWAutoBattlerCombatSimulator::StaticClass();
    }
    Simulator = NewObject<UUWAutoBattlerCombatSimulator>(this, ClassToUse);
    return Simulator;
}

void UUWAutoBattlerSubsystem::TryAutoMergeForPlayer(int32 PlayerID, FName UnitID)
{
    FUWAutoBattlerPlayerState* State = PlayerStates.Find(PlayerID);
    if (!State || UnitID.IsNone())
    {
        return;
    }

    // Look for 3 units of the same UnitID + StarLevel anywhere (bench + board).
    // Repeat until no merges left (a 3-star can arise from 3 2-stars).
    auto FindAndMerge = [State, UnitID]() -> bool
    {
        for (int32 Star = 1; Star <= 2; ++Star)
        {
            // Gather indices across bench (negative-encoded) and board (positive).
            TArray<int32> BenchIdx;
            TArray<int32> BoardIdx;
            for (int32 i = 0; i < State->Bench.Num(); ++i)
            {
                if (State->Bench[i].UnitID == UnitID && State->Bench[i].StarLevel == Star)
                {
                    BenchIdx.Add(i);
                }
            }
            for (int32 i = 0; i < State->Board.Num(); ++i)
            {
                if (State->Board[i].UnitID == UnitID && State->Board[i].StarLevel == Star)
                {
                    BoardIdx.Add(i);
                }
            }
            if (BenchIdx.Num() + BoardIdx.Num() >= 3)
            {
                // Promote the first found copy. Remove the other two.
                // Prefer keeping a board copy so the upgrade visibly happens on the board.
                int32 KeepBench = -1;
                int32 KeepBoard = -1;
                if (BoardIdx.Num() > 0) { KeepBoard = BoardIdx[0]; }
                else                    { KeepBench = BenchIdx[0]; }

                // Build a "to remove" list (descending order so removal indices stay valid).
                TArray<int32> RemoveBench;
                TArray<int32> RemoveBoard;
                int32 RemainingToRemove = 2; // we keep one, remove two

                // We must NOT remove the keep slot.
                for (int32 i : BoardIdx)
                {
                    if (RemainingToRemove == 0) break;
                    if (i == KeepBoard) continue;
                    RemoveBoard.Add(i);
                    --RemainingToRemove;
                }
                for (int32 i : BenchIdx)
                {
                    if (RemainingToRemove == 0) break;
                    if (i == KeepBench) continue;
                    RemoveBench.Add(i);
                    --RemainingToRemove;
                }

                // Promote the kept slot.
                if (KeepBoard >= 0)
                {
                    ++State->Board[KeepBoard].StarLevel;
                }
                else if (KeepBench >= 0)
                {
                    ++State->Bench[KeepBench].StarLevel;
                }

                RemoveBoard.Sort([](const int32& A, const int32& B){ return A > B; });
                RemoveBench.Sort([](const int32& A, const int32& B){ return A > B; });
                for (int32 i : RemoveBoard) { State->Board.RemoveAt(i); }
                for (int32 i : RemoveBench) { State->Bench.RemoveAt(i); }
                return true;
            }
        }
        return false;
    };

    // Repeat merge passes: a fresh 2-star could trigger a 3-star merge.
    while (FindAndMerge()) { /* keep merging */ }
}

void UUWAutoBattlerSubsystem::PairPlayersForCombat(TArray<TPair<int32, int32>>& OutPairs) const
{
    OutPairs.Reset();

    TArray<int32> Alive;
    for (const TPair<int32, FUWAutoBattlerPlayerState>& KV : PlayerStates)
    {
        if (!KV.Value.bEliminated)
        {
            Alive.Add(KV.Key);
        }
    }

    if (Alive.Num() == 0)
    {
        return;
    }

    // PlayerStates is a TMap: the order players come out in depends on hashing,
    // not on the match. Sort first so the shuffle below has a stable input --
    // otherwise the same seed produces different pairings in different runs.
    Alive.Sort();

    // Shuffle for random pairing, drawn from the match stream.
    for (int32 i = Alive.Num() - 1; i > 0; --i)
    {
        const int32 Swap = MatchRng.RandRange(0, i);
        Alive.Swap(i, Swap);
    }

    if (Alive.Num() == 1)
    {
        // Solo survivor fights themselves (mirror match — common autobattler fallback
        // when player count is odd or only one human is left vs ghost board).
        OutPairs.Emplace(Alive[0], Alive[0]);
        return;
    }

    for (int32 i = 0; i + 1 < Alive.Num(); i += 2)
    {
        OutPairs.Emplace(Alive[i], Alive[i + 1]);
    }
    // Odd remainder → mirror match for last unpaired player.
    if (Alive.Num() % 2 == 1)
    {
        OutPairs.Emplace(Alive.Last(), Alive.Last());
    }
}

int32 UUWAutoBattlerSubsystem::GetBoardCapacityForLevel(int32 Level) const
{
    return FMath::Clamp(Level, 1, 9);
}
