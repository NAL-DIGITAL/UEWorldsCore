// Copyright NALWorlds Team. All Rights Reserved.

#include "AutoBattler/UWAutoBattlerCombatSimulator.h"
#include "AutoBattler/UWAutoBattlerSubsystem.h"
#include "Engine/World.h"

UUWAutoBattlerCombatSimulator::UUWAutoBattlerCombatSimulator()
{
    StarHPMultipliers = { 1.0f, 1.8f, 3.2f };
    StarDamageMultipliers = { 1.0f, 1.8f, 3.2f };
    Rng.Initialize(Seed);
}

void UUWAutoBattlerCombatSimulator::SetSeed(int32 InSeed)
{
    Seed = InSeed;
    Rng.Initialize(InSeed);
}

const FUWAutoBattlerUnitData* UUWAutoBattlerCombatSimulator::FindUnitData(FName UnitID) const
{
    if (UUWAutoBattlerSubsystem* Sub = CachedSubsystem.Get())
    {
        return Sub->FindUnitData(UnitID);
    }
    return nullptr;
}

int32 UUWAutoBattlerCombatSimulator::FindNearestEnemy(
    const FUWAutoBattlerUnitInstance& Self,
    const TArray<FUWAutoBattlerUnitInstance>& OtherBoard) const
{
    int32 BestIdx = -1;
    int32 BestDist = MAX_int32;
    for (int32 i = 0; i < OtherBoard.Num(); ++i)
    {
        if (!OtherBoard[i].bAlive) continue;
        const int32 DX = FMath::Abs(OtherBoard[i].BoardPos.X - Self.BoardPos.X);
        const int32 DY = FMath::Abs(OtherBoard[i].BoardPos.Y - Self.BoardPos.Y);
        // Chebyshev distance (8-direction grid).
        const int32 Dist = FMath::Max(DX, DY);
        if (Dist < BestDist)
        {
            BestDist = Dist;
            BestIdx = i;
        }
    }
    return BestIdx;
}

void UUWAutoBattlerCombatSimulator::ApplyPreCombatBuffs(
    TArray<FUWAutoBattlerUnitInstance>& Board,
    const TArray<FUWAutoBattlerSynergy>& InSynergies,
    const TMap<FName, int32>& PlayerSynergies,
    TArray<float>& OutEffectiveHP,
    TArray<float>& OutEffectiveDmg) const
{
    OutEffectiveHP.SetNum(Board.Num());
    OutEffectiveDmg.SetNum(Board.Num());

    // Synergy buff lookup: tier -> {hpMult, dmgMult}.
    // For prototyping we encode tier as a simple +10% HP and +5% damage per tier
    // per matching synergy. Designers can swap EffectIDs out for data-driven buffs later.
    TMap<FName, int32> SynergyBuffTier = PlayerSynergies;

    for (int32 i = 0; i < Board.Num(); ++i)
    {
        FUWAutoBattlerUnitInstance& Inst = Board[i];
        const FUWAutoBattlerUnitData* Data = FindUnitData(Inst.UnitID);

        float HPMult = 1.0f;
        float DmgMult = 1.0f;
        const int32 StarIdx = FMath::Clamp(Inst.StarLevel - 1, 0, 2);
        if (StarHPMultipliers.IsValidIndex(StarIdx))
        {
            HPMult *= StarHPMultipliers[StarIdx];
        }
        if (StarDamageMultipliers.IsValidIndex(StarIdx))
        {
            DmgMult *= StarDamageMultipliers[StarIdx];
        }

        if (Data)
        {
            // Apply synergy buffs for each synergy this unit belongs to.
            for (const FName& SynID : Data->Synergies)
            {
                if (const int32* Tier = SynergyBuffTier.Find(SynID))
                {
                    HPMult  *= (1.0f + 0.10f * static_cast<float>(*Tier));
                    DmgMult *= (1.0f + 0.05f * static_cast<float>(*Tier));
                }
            }

            const float MaxHP = Data->MaxHP * HPMult;
            const float Dmg = Data->Damage * DmgMult;
            OutEffectiveHP[i] = MaxHP;
            OutEffectiveDmg[i] = Dmg;
            Inst.CurrentHP = MaxHP;
            Inst.Mana = 0.0f;
            Inst.bAlive = true;
        }
        else
        {
            // Unknown unit — make it dead so the sim ignores it.
            OutEffectiveHP[i] = 0.0f;
            OutEffectiveDmg[i] = 0.0f;
            Inst.CurrentHP = 0.0f;
            Inst.bAlive = false;
        }
    }
}

void UUWAutoBattlerCombatSimulator::SimulateBattle(
    const TArray<FUWAutoBattlerUnitInstance>& Board1,
    const TArray<FUWAutoBattlerUnitInstance>& Board2,
    const TArray<FUWAutoBattlerSynergy>& InSynergies,
    const TMap<FName, int32>& Player1Synergies,
    const TMap<FName, int32>& Player2Synergies,
    int32 RoundNumber,
    int32& OutDamageDealt,
    int32& OutWinnerIdx)
{
    OutDamageDealt = 0;
    OutWinnerIdx = -1;

    // Cache subsystem for FindUnitData lookups. Outer is the subsystem.
    CachedSubsystem = Cast<UUWAutoBattlerSubsystem>(GetOuter());

    // Edge case: an empty board auto-loses.
    if (Board1.Num() == 0 && Board2.Num() == 0)
    {
        return;
    }
    if (Board1.Num() == 0)
    {
        OutWinnerIdx = 1;
        OutDamageDealt = RoundNumber + Board2.Num();
        return;
    }
    if (Board2.Num() == 0)
    {
        OutWinnerIdx = 0;
        OutDamageDealt = RoundNumber + Board1.Num();
        return;
    }

    TArray<FUWAutoBattlerUnitInstance> WorkB1 = Board1;
    TArray<FUWAutoBattlerUnitInstance> WorkB2 = Board2;
    TArray<float> Dmg1, Dmg2, HP1, HP2;
    TArray<float> AttackTimers1, AttackTimers2;
    ApplyPreCombatBuffs(WorkB1, InSynergies, Player1Synergies, HP1, Dmg1);
    ApplyPreCombatBuffs(WorkB2, InSynergies, Player2Synergies, HP2, Dmg2);
    AttackTimers1.SetNumZeroed(WorkB1.Num());
    AttackTimers2.SetNumZeroed(WorkB2.Num());

    const float dt = StepSeconds;
    const int32 MaxSteps = FMath::Max(1, FMath::CeilToInt(MaxSimulationSeconds / dt));

    auto StepBoard = [&](
        TArray<FUWAutoBattlerUnitInstance>& Self,
        TArray<FUWAutoBattlerUnitInstance>& Other,
        TArray<float>& SelfDmg,
        TArray<float>& SelfTimers)
    {
        for (int32 i = 0; i < Self.Num(); ++i)
        {
            FUWAutoBattlerUnitInstance& Me = Self[i];
            if (!Me.bAlive) continue;

            const int32 EnemyIdx = FindNearestEnemy(Me, Other);
            if (EnemyIdx == -1) continue;

            FUWAutoBattlerUnitInstance& Enemy = Other[EnemyIdx];

            const FUWAutoBattlerUnitData* MyData = FindUnitData(Me.UnitID);
            const float MyRange = MyData ? MyData->Range : 1.0f;
            const float MySpeed = MyData ? MyData->AttackSpeed : 1.0f;

            const int32 DX = FMath::Abs(Enemy.BoardPos.X - Me.BoardPos.X);
            const int32 DY = FMath::Abs(Enemy.BoardPos.Y - Me.BoardPos.Y);
            const int32 Dist = FMath::Max(DX, DY);

            if (static_cast<float>(Dist) <= MyRange)
            {
                // In range — attack.
                SelfTimers[i] += MySpeed * dt;
                while (SelfTimers[i] >= 1.0f)
                {
                    SelfTimers[i] -= 1.0f;

                    float DmgValue = SelfDmg[i];
                    if (Rng.FRand() < CritChance)
                    {
                        DmgValue *= CritMultiplier;
                    }
                    Enemy.CurrentHP -= DmgValue;
                    Me.Mana = FMath::Clamp(Me.Mana + 10.0f, 0.0f, 100.0f);
                    if (Enemy.CurrentHP <= 0.0f)
                    {
                        Enemy.bAlive = false;
                        Enemy.CurrentHP = 0.0f;
                        break;
                    }
                }
            }
            else
            {
                // Move one cell closer (linear).
                const int32 StepX = FMath::Clamp(Enemy.BoardPos.X - Me.BoardPos.X, -1, 1);
                const int32 StepY = FMath::Clamp(Enemy.BoardPos.Y - Me.BoardPos.Y, -1, 1);
                // Apply movement once per second (so range-2 units take ~1s to close).
                SelfTimers[i] += dt;
                if (SelfTimers[i] >= 1.0f)
                {
                    SelfTimers[i] -= 1.0f;
                    const FIntPoint NewPos(Me.BoardPos.X + StepX, Me.BoardPos.Y + StepY);
                    // Avoid stepping onto another unit's cell.
                    bool bBlocked = false;
                    for (const FUWAutoBattlerUnitInstance& U : Self)
                    {
                        if (&U != &Me && U.bAlive && U.BoardPos == NewPos) { bBlocked = true; break; }
                    }
                    for (const FUWAutoBattlerUnitInstance& U : Other)
                    {
                        if (U.bAlive && U.BoardPos == NewPos) { bBlocked = true; break; }
                    }
                    if (!bBlocked)
                    {
                        Me.BoardPos = NewPos;
                    }
                }
            }
        }
    };

    auto BoardAlive = [](const TArray<FUWAutoBattlerUnitInstance>& B) -> int32
    {
        int32 N = 0;
        for (const FUWAutoBattlerUnitInstance& U : B) if (U.bAlive) ++N;
        return N;
    };

    int32 Step = 0;
    while (Step < MaxSteps)
    {
        // Two-phase step so both sides get equal opportunity per tick.
        StepBoard(WorkB1, WorkB2, Dmg1, AttackTimers1);
        StepBoard(WorkB2, WorkB1, Dmg2, AttackTimers2);

        const int32 A1 = BoardAlive(WorkB1);
        const int32 A2 = BoardAlive(WorkB2);
        if (A1 == 0 || A2 == 0)
        {
            if (A1 > 0)       OutWinnerIdx = 0;
            else if (A2 > 0)  OutWinnerIdx = 1;
            else              OutWinnerIdx = -1;
            break;
        }
        ++Step;
    }

    // Damage formula: loss damage = base round damage + 1 per surviving enemy unit.
    const int32 Alive1 = BoardAlive(WorkB1);
    const int32 Alive2 = BoardAlive(WorkB2);
    constexpr int32 BasePerRound = 2;
    if (OutWinnerIdx == 0)
    {
        OutDamageDealt = BasePerRound + (RoundNumber / 3) + Alive1;
    }
    else if (OutWinnerIdx == 1)
    {
        OutDamageDealt = BasePerRound + (RoundNumber / 3) + Alive2;
    }
    else
    {
        // Tie — partial damage to both sides (handled by caller).
        OutDamageDealt = BasePerRound + (RoundNumber / 3);
    }
}
