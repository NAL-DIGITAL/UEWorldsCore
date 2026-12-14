// Copyright NALWorlds Team. All Rights Reserved.

// Re-enabled 2026-09-08 (wave D2). The file sat inside `#if 0` because it called
// SetSeed / SetMatchSeed, which a refactor had removed — and with them the
// autobattler's determinism, while the class comment kept promising it. Both
// APIs are back, both now draw from a real FRandomStream, and the TMap iteration
// orders that silently broke reproducibility are sorted. See
// UWLife/docs/DUPLICATES_AND_OWNERSHIP.md §3.

#include "Misc/AutomationTest.h"
#include "AutoBattler/UWAutoBattlerSubsystem.h"
#include "AutoBattler/UWAutoBattlerCombatSimulator.h"
#include "AutoBattler/UWAutoBattlerTypes.h"
#include "UObject/Package.h"
#include "Algo/Reverse.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UWAutoBattlerTest
{
	/** Build a deterministic test board of Count units at row RowOffset. */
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

	static FUWAutoBattlerUnitData MakeUnit(const TCHAR* ID, int32 Tier, float MaxHP, float Damage,
										   float AttackSpeed, float Range)
	{
		FUWAutoBattlerUnitData D;
		D.UnitID = FName(ID);
		D.Tier = Tier;
		D.Cost = Tier;
		D.MaxHP = MaxHP;
		D.Damage = Damage;
		D.AttackSpeed = AttackSpeed;
		D.Range = Range;
		return D;
	}

	/** The two units the combat tests fight with. */
	static void RegisterCombatUnits(UUWAutoBattlerSubsystem* Subsys)
	{
		Subsys->RegisterUnit(MakeUnit(TEXT("Warrior"), 1, 100.0f, 25.0f, 1.0f, 1.0f));
		Subsys->RegisterUnit(MakeUnit(TEXT("Mage"),    2,  80.0f, 35.0f, 0.9f, 4.0f));
	}

	/**
	 * Six tier-1 units, so a 5-slot shop at level 1 has something to choose
	 * between. Returned in a fixed order; the shop tests register them forwards
	 * on one subsystem and backwards on another.
	 */
	static TArray<FUWAutoBattlerUnitData> ShopPool()
	{
		return {
			MakeUnit(TEXT("Archer"),  1, 90.0f,  20.0f, 1.1f, 3.0f),
			MakeUnit(TEXT("Brawler"), 1, 120.0f, 18.0f, 1.0f, 1.0f),
			MakeUnit(TEXT("Cleric"),  1, 95.0f,  14.0f, 0.8f, 2.0f),
			MakeUnit(TEXT("Duelist"), 1, 100.0f, 24.0f, 1.2f, 1.0f),
			MakeUnit(TEXT("Engineer"),1, 105.0f, 16.0f, 0.9f, 2.0f),
			MakeUnit(TEXT("Fencer"),  1, 98.0f,  22.0f, 1.15f, 1.0f),
		};
	}

	/** Seed a subsystem, register one player, and record ShopCount shop rolls. */
	static TArray<FName> RecordShopSequence(UUWAutoBattlerSubsystem* Subsys, int32 Seed, int32 ShopCount)
	{
		Subsys->SetMatchSeed(Seed);
		Subsys->RegisterPlayer(1);

		TArray<FName> Sequence;
		const FUWAutoBattlerPlayerState* State = Subsys->GetPlayerState(1);
		if (State)
		{
			Sequence.Append(State->Shop.AvailableUnits);
		}
		for (int32 i = 1; i < ShopCount; ++i)
		{
			Subsys->RefreshShop(1, /*bFree=*/ true);
			State = Subsys->GetPlayerState(1);
			if (State)
			{
				Sequence.Append(State->Shop.AvailableUnits);
			}
		}
		return Sequence;
	}
}

// =============================================================================
// 1. Two simulators seeded identically resolve a battle identically.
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
	if (!SubA || !SubB) { return false; }

	UWAutoBattlerTest::RegisterCombatUnits(SubA);
	UWAutoBattlerTest::RegisterCombatUnits(SubB);

	// Outer must be the subsystem: the simulator reaches unit data through GetOuter().
	UUWAutoBattlerCombatSimulator* SimA = NewObject<UUWAutoBattlerCombatSimulator>(SubA);
	UUWAutoBattlerCombatSimulator* SimB = NewObject<UUWAutoBattlerCombatSimulator>(SubB);
	TestNotNull(TEXT("SimA"), SimA);
	TestNotNull(TEXT("SimB"), SimB);
	if (!SimA || !SimB) { return false; }

	const TArray<FUWAutoBattlerUnitInstance> Board1 = UWAutoBattlerTest::MakeBoard(TEXT("Warrior"), 3, 0);
	const TArray<FUWAutoBattlerUnitInstance> Board2 = UWAutoBattlerTest::MakeBoard(TEXT("Mage"), 3, 7);
	const TArray<FUWAutoBattlerSynergy> Synergies;
	TMap<FName, int32> P1Syn, P2Syn;

	int32 OutDmgA = 0, OutWinnerA = -2;
	SimA->SetSeed(42);
	SimA->SimulateBattle(Board1, Board2, Synergies, P1Syn, P2Syn, /*RoundNumber=*/ 5, OutDmgA, OutWinnerA);

	int32 OutDmgB = 0, OutWinnerB = -2;
	SimB->SetSeed(42);
	SimB->SimulateBattle(Board1, Board2, Synergies, P1Syn, P2Syn, /*RoundNumber=*/ 5, OutDmgB, OutWinnerB);

	TestEqual(TEXT("Same-seed damage matches"), OutDmgA, OutDmgB);
	TestEqual(TEXT("Same-seed winner matches"), OutWinnerA, OutWinnerB);
	TestTrue(TEXT("Winner is one of {-1,0,1}"),
		OutWinnerA == -1 || OutWinnerA == 0 || OutWinnerA == 1);

	// Negative control: the seed has to actually reach the crit roll. A crit
	// chance of 1.0 and one of 0.0 must not produce the same battle — if they
	// do, the RNG is not being consulted at all and the checks above are vacuous.
	{
		UUWAutoBattlerCombatSimulator* Always = NewObject<UUWAutoBattlerCombatSimulator>(SubA);
		UUWAutoBattlerCombatSimulator* Never  = NewObject<UUWAutoBattlerCombatSimulator>(SubA);
		Always->CritChance = 1.0f;
		Never->CritChance  = 0.0f;

		int32 DmgAlways = 0, WinAlways = -2, DmgNever = 0, WinNever = -2;
		Always->SetSeed(42);
		Always->SimulateBattle(Board1, Board2, Synergies, P1Syn, P2Syn, 5, DmgAlways, WinAlways);
		Never->SetSeed(42);
		Never->SimulateBattle(Board1, Board2, Synergies, P1Syn, P2Syn, 5, DmgNever, WinNever);

		TestTrue(TEXT("Crit roll actually affects the outcome (negative control)"),
			DmgAlways != DmgNever || WinAlways != WinNever);
	}

	return true;
}

// =============================================================================
// 2. The match seed reproduces the shop sequence.
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWAutoBattlerMatchSeedRepeatabilityTest,
	"UWTests.Gameplay.AutoBattler.MatchSeedRepeatability",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWAutoBattlerMatchSeedRepeatabilityTest::RunTest(const FString& Parameters)
{
	const TArray<FUWAutoBattlerUnitData> Pool = UWAutoBattlerTest::ShopPool();

	auto MakeSubsystem = [&Pool]() -> UUWAutoBattlerSubsystem*
	{
		UUWAutoBattlerSubsystem* S = NewObject<UUWAutoBattlerSubsystem>(GetTransientPackage());
		for (const FUWAutoBattlerUnitData& U : Pool)
		{
			S->RegisterUnit(U);
		}
		return S;
	};

	UUWAutoBattlerSubsystem* A = MakeSubsystem();
	UUWAutoBattlerSubsystem* B = MakeSubsystem();
	TestNotNull(TEXT("A"), A);
	TestNotNull(TEXT("B"), B);
	if (!A || !B) { return false; }

	const TArray<FName> SeqA = UWAutoBattlerTest::RecordShopSequence(A, 42, /*ShopCount=*/ 5);
	const TArray<FName> SeqB = UWAutoBattlerTest::RecordShopSequence(B, 42, /*ShopCount=*/ 5);

	TestTrue(TEXT("Shop sequence is non-empty"), SeqA.Num() > 0);
	TestEqual(TEXT("Same seed yields the same number of shop slots"), SeqA.Num(), SeqB.Num());
	if (SeqA.Num() == SeqB.Num())
	{
		bool bIdentical = true;
		for (int32 i = 0; i < SeqA.Num(); ++i)
		{
			if (SeqA[i] != SeqB[i]) { bIdentical = false; break; }
		}
		TestTrue(TEXT("Same seed yields the same shop sequence"), bIdentical);
	}

	// Negative control: if the seed were ignored, every subsystem would produce
	// the same sequence and the check above would pass for the wrong reason.
	UUWAutoBattlerSubsystem* C = MakeSubsystem();
	TestNotNull(TEXT("C"), C);
	if (C)
	{
		const TArray<FName> SeqC = UWAutoBattlerTest::RecordShopSequence(C, 4242, /*ShopCount=*/ 5);
		TestTrue(TEXT("A different seed yields a different shop sequence (negative control)"),
			SeqC != SeqA);
	}

	return true;
}

// =============================================================================
// 3. Re-seeding rewinds the simulator: two sequential battles on the same
//    object with the same pre-seed produce identical output.
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWAutoBattlerReseedRewindsTest,
	"UWTests.Gameplay.AutoBattler.ReseedRewinds",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWAutoBattlerReseedRewindsTest::RunTest(const FString& Parameters)
{
	UUWAutoBattlerSubsystem* Sub = NewObject<UUWAutoBattlerSubsystem>(GetTransientPackage());
	TestNotNull(TEXT("Sub"), Sub);
	if (!Sub) { return false; }
	UWAutoBattlerTest::RegisterCombatUnits(Sub);

	UUWAutoBattlerCombatSimulator* Sim = NewObject<UUWAutoBattlerCombatSimulator>(Sub);
	TestNotNull(TEXT("Sim"), Sim);
	if (!Sim) { return false; }

	const TArray<FUWAutoBattlerUnitInstance> Board1 = UWAutoBattlerTest::MakeBoard(TEXT("Warrior"), 4, 0);
	const TArray<FUWAutoBattlerUnitInstance> Board2 = UWAutoBattlerTest::MakeBoard(TEXT("Warrior"), 4, 7);
	const TArray<FUWAutoBattlerSynergy> Synergies;
	TMap<FName, int32> P1Syn, P2Syn;

	int32 D1 = 0, W1 = -2;
	Sim->SetSeed(1337);
	Sim->SimulateBattle(Board1, Board2, Synergies, P1Syn, P2Syn, 3, D1, W1);

	int32 D2 = 0, W2 = -2;
	Sim->SetSeed(1337); // rewind
	Sim->SimulateBattle(Board1, Board2, Synergies, P1Syn, P2Syn, 3, D2, W2);

	TestEqual(TEXT("Replay damage matches"), D1, D2);
	TestEqual(TEXT("Replay winner matches"), W1, W2);
	TestEqual(TEXT("GetSeed reports the seed in force"), Sim->GetSeed(), 1337);

	return true;
}

// =============================================================================
// 4. Registration order must not change the shop.
//
//    This is the check that would have caught the real defect: the shop picks
//    a unit by index out of a bucket that was filled by iterating a TMap. Same
//    seed, same units, different registration order — different shop. Seeding
//    alone does not fix that; the buckets have to be sorted.
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWAutoBattlerShopIndependentOfRegistrationOrderTest,
	"UWTests.Gameplay.AutoBattler.ShopIndependentOfRegistrationOrder",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FUWAutoBattlerShopIndependentOfRegistrationOrderTest::RunTest(const FString& Parameters)
{
	TArray<FUWAutoBattlerUnitData> Forwards = UWAutoBattlerTest::ShopPool();
	TArray<FUWAutoBattlerUnitData> Backwards = Forwards;
	Algo::Reverse(Backwards);

	UUWAutoBattlerSubsystem* A = NewObject<UUWAutoBattlerSubsystem>(GetTransientPackage());
	UUWAutoBattlerSubsystem* B = NewObject<UUWAutoBattlerSubsystem>(GetTransientPackage());
	TestNotNull(TEXT("A"), A);
	TestNotNull(TEXT("B"), B);
	if (!A || !B) { return false; }

	for (const FUWAutoBattlerUnitData& U : Forwards)  { A->RegisterUnit(U); }
	for (const FUWAutoBattlerUnitData& U : Backwards) { B->RegisterUnit(U); }

	const TArray<FName> SeqA = UWAutoBattlerTest::RecordShopSequence(A, 2026, /*ShopCount=*/ 6);
	const TArray<FName> SeqB = UWAutoBattlerTest::RecordShopSequence(B, 2026, /*ShopCount=*/ 6);

	TestTrue(TEXT("Shop sequence is non-empty"), SeqA.Num() > 0);
	TestTrue(TEXT("Shop draws more than one distinct unit"),
		TSet<FName>(SeqA).Num() > 1);
	TestTrue(TEXT("Registration order does not change the shop"), SeqA == SeqB);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
