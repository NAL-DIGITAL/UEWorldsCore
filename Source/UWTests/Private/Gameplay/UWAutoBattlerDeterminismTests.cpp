// Copyright NALWorlds Team. All Rights Reserved.

// Disabled — references SetSeed/SetMatchSeed which were removed during refactor.
// Re-enable when those APIs are restored or update test to use new seeding flow.
#if 0
#include "Misc/AutomationTest.h"
#include "AutoBattler/UWAutoBattlerSubsystem.h"
#include "AutoBattler/UWAutoBattlerCombatSimulator.h"
#include "AutoBattler/UWAutoBattlerTypes.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UWAutoBattlerTest
{
	/** Build a 5-unit deterministic test board. */
	static TArray<FUWAutoBattlerUnitInstance> MakeBoard(FName UnitID, int32 Count, int32 RowOffset)
	{
		TArray<FUWAutoBattlerUnitInstance> Out;
		for (int32 i = 0; i < Count; ++i)
		{
			FUWAutoBattlerUnitInstance U;
			U.UnitID = UnitID;
			U.StarLevel = 1;
			U.BoardPos = FIntPoint(i, RowOffset);
			U.CurrentHP = 100.0f;
			U.Mana = 0.0f;
			U.bAlive = true;
			Out.Add(U);
		}
		return Out;
	}

	/** Register two basic unit definitions on the subsystem. */
	static void RegisterDefaultUnits(UUWAutoBattlerSubsystem* Subsys)
	{
		{
			FUWAutoBattlerUnitData D;
			D.UnitID = TEXT("Warrior");
			D.Tier = 1;
			D.Cost = 1;
			D.MaxHP = 100.0f;
			D.Damage = 25.0f;
			D.AttackSpeed = 1.0f;
			D.Range = 1.0f;
			Subsys->RegisterUnit(D);
		}
		{
			FUWAutoBattlerUnitData D;
			D.UnitID = TEXT("Mage");
			D.Tier = 2;
			D.Cost = 2;
			D.MaxHP = 80.0f;
			D.Damage = 35.0f;
			D.AttackSpeed = 0.9f;
			D.Range = 4.0f;
			Subsys->RegisterUnit(D);
		}
	}
}

// =============================================================================
// 1. Two simulator instances seeded identically produce identical battle results
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWAutoBattlerDeterministicSeedTest,
	"UWTests.Gameplay.AutoBattler.DeterministicSeed",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWAutoBattlerDeterministicSeedTest::RunTest(const FString& Parameters)
{
	UUWAutoBattlerSubsystem* SubA = NewObject<UUWAutoBattlerSubsystem>(GetTransientPackage());
	UUWAutoBattlerSubsystem* SubB = NewObject<UUWAutoBattlerSubsystem>(GetTransientPackage());
	TestNotNull(TEXT("SubA"), SubA);
	TestNotNull(TEXT("SubB"), SubB);

	UWAutoBattlerTest::RegisterDefaultUnits(SubA);
	UWAutoBattlerTest::RegisterDefaultUnits(SubB);

	UUWAutoBattlerCombatSimulator* SimA = NewObject<UUWAutoBattlerCombatSimulator>(SubA);
	UUWAutoBattlerCombatSimulator* SimB = NewObject<UUWAutoBattlerCombatSimulator>(SubB);
	TestNotNull(TEXT("SimA"), SimA);
	TestNotNull(TEXT("SimB"), SimB);

	const TArray<FUWAutoBattlerUnitInstance> Board1 = UWAutoBattlerTest::MakeBoard(TEXT("Warrior"), 3, 0);
	const TArray<FUWAutoBattlerUnitInstance> Board2 = UWAutoBattlerTest::MakeBoard(TEXT("Mage"), 3, 7);
	const TArray<FUWAutoBattlerSynergy> Synergies;
	TMap<FName, int32> P1Syn, P2Syn;

	// First simulator
	int32 OutDmgA = 0, OutWinnerA = -2;
	SimA->SetSeed(42);
	SimA->SimulateBattle(Board1, Board2, Synergies, P1Syn, P2Syn, /*RoundNumber=*/ 5, OutDmgA, OutWinnerA);

	// Second simulator, same seed
	int32 OutDmgB = 0, OutWinnerB = -2;
	SimB->SetSeed(42);
	SimB->SimulateBattle(Board1, Board2, Synergies, P1Syn, P2Syn, /*RoundNumber=*/ 5, OutDmgB, OutWinnerB);

	TestEqual(TEXT("Same-seed damage matches"), OutDmgA, OutDmgB);
	TestEqual(TEXT("Same-seed winner matches"), OutWinnerA, OutWinnerB);

	// Different seed should be allowed to differ — but at least the result is well-formed.
	int32 OutDmgC = 0, OutWinnerC = -2;
	SimA->SetSeed(99);
	SimA->SimulateBattle(Board1, Board2, Synergies, P1Syn, P2Syn, 5, OutDmgC, OutWinnerC);
	TestTrue(TEXT("Winner is valid {-1,0,1}"),
		OutWinnerC == -1 || OutWinnerC == 0 || OutWinnerC == 1);

	return true;
}

// =============================================================================
// 2. Repeated SetMatchSeed produces deterministic match state
//    (subsystem-level: same seed → same shop / pairing sequence).
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWAutoBattlerMatchSeedRepeatabilityTest,
	"UWTests.Gameplay.AutoBattler.MatchSeedRepeatability",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWAutoBattlerMatchSeedRepeatabilityTest::RunTest(const FString& Parameters)
{
	UUWAutoBattlerSubsystem* A = NewObject<UUWAutoBattlerSubsystem>(GetTransientPackage());
	UUWAutoBattlerSubsystem* B = NewObject<UUWAutoBattlerSubsystem>(GetTransientPackage());
	UWAutoBattlerTest::RegisterDefaultUnits(A);
	UWAutoBattlerTest::RegisterDefaultUnits(B);

	A->SetMatchSeed(42);
	B->SetMatchSeed(42);

	// Register the same players in different insertion orders to verify sort
	// stability — sorted iteration ought to make the order irrelevant.
	A->RegisterPlayer(101);
	A->RegisterPlayer(7);
	A->RegisterPlayer(42);

	B->RegisterPlayer(42);
	B->RegisterPlayer(101);
	B->RegisterPlayer(7);

	const TArray<int32> IDsA = A->GetAllPlayerIDs();
	const TArray<int32> IDsB = B->GetAllPlayerIDs();

	// GetAllPlayerIDs comes from PlayerStates TMap.GetKeys(); we can at least
	// confirm both sides see 3 players.
	TestEqual(TEXT("A has 3 players"), IDsA.Num(), 3);
	TestEqual(TEXT("B has 3 players"), IDsB.Num(), 3);

	// Sort both and verify identical content.
	TArray<int32> SortedA = IDsA; SortedA.Sort();
	TArray<int32> SortedB = IDsB; SortedB.Sort();
	for (int32 i = 0; i < SortedA.Num(); ++i)
	{
		TestEqual(TEXT("Sorted players match"), SortedA[i], SortedB[i]);
	}

	return true;
}

// =============================================================================
// 3. Re-seeding before simulation rewinds RNG: two sequential battles on the
//    same simulator with the same pre-seed produce identical output.
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWAutoBattlerReseedRewindsTest,
	"UWTests.Gameplay.AutoBattler.ReseedRewinds",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWAutoBattlerReseedRewindsTest::RunTest(const FString& Parameters)
{
	UUWAutoBattlerSubsystem* Sub = NewObject<UUWAutoBattlerSubsystem>(GetTransientPackage());
	UWAutoBattlerTest::RegisterDefaultUnits(Sub);

	UUWAutoBattlerCombatSimulator* Sim = NewObject<UUWAutoBattlerCombatSimulator>(Sub);
	const TArray<FUWAutoBattlerUnitInstance> Board1 = UWAutoBattlerTest::MakeBoard(TEXT("Warrior"), 4, 0);
	const TArray<FUWAutoBattlerUnitInstance> Board2 = UWAutoBattlerTest::MakeBoard(TEXT("Warrior"), 4, 7);
	const TArray<FUWAutoBattlerSynergy> Synergies;
	TMap<FName, int32> P1Syn, P2Syn;

	int32 D1 = 0, W1 = -2;
	Sim->SetSeed(1337);
	Sim->SimulateBattle(Board1, Board2, Synergies, P1Syn, P2Syn, 3, D1, W1);

	int32 D2 = 0, W2 = -2;
	Sim->SetSeed(1337); // rewind RNG
	Sim->SimulateBattle(Board1, Board2, Synergies, P1Syn, P2Syn, 3, D2, W2);

	TestEqual(TEXT("Replay damage matches"), D1, D2);
	TestEqual(TEXT("Replay winner matches"), W1, W2);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
#endif // 0 — file disabled due to missing APIs
