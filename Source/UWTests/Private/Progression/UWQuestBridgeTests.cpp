// Copyright NALWorlds Team. All Rights Reserved.
//
// Wave D2 (2026-09-08): the bridge from a generated quest to the live quest
// runtime, and the single quest-by-ID lookup the job system now uses.
//
// Both existed only in comments before this. UUWQuestGenSubsystem promised to
// register generated quests with "the live quest system" and only re-broadcast
// a delegate; UUWJobSubsystem looked up a class named UWQuestSubsystem, which
// has never existed in this plugin, so every job dispatched zero quests without
// saying so. See UWLife/docs/DUPLICATES_AND_OWNERSHIP.md §3.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Engine/GameInstance.h"
#include "QuestGen/UWQuestGenSubsystem.h"
#include "QuestGen/UWQuestGrammarTypes.h"
#include "QuestGen/UWQuestGenTags.h"
#include "Quest/UWQuest.h"
#include "Quest/UWQuestComponent.h"
#include "Quest/UWQuestTypes.h"

namespace UWQuestBridgeTest
{
	/** A generation context with enough world grounding for every motif. */
	static FUWQuestGenerationContext MakeContext(int32 Seed)
	{
		FUWQuestGenerationContext Ctx;
		Ctx.RandomSeed = Seed;
		Ctx.PlayerLevel = 5;
		Ctx.WorldRegion = FName(TEXT("StarterValley"));
		Ctx.AvailableEnemyTypes = { FName(TEXT("Wolf")), FName(TEXT("Goblin")) };
		Ctx.AvailableItems      = { FName(TEXT("Herb")), FName(TEXT("Ore")) };
		Ctx.AvailableLocations  = { FName(TEXT("Forest")), FName(TEXT("Mountain")) };
		return Ctx;
	}

	/**
	 * UUWQuestGenSubsystem is a UGameInstanceSubsystem, so its ClassWithin is
	 * UGameInstance: constructing one under the transient package trips a
	 * CoreUObject ensure. A bare game instance is a legal outer and needs no
	 * world, which keeps these tests headless.
	 */
	static UUWQuestGenSubsystem* MakeGenerator()
	{
		UGameInstance* OwningInstance = NewObject<UGameInstance>(GetTransientPackage());
		UUWQuestGenSubsystem* Subsystem = NewObject<UUWQuestGenSubsystem>(OwningInstance);
		Subsystem->EnsureExpander();
		Subsystem->BuildDefaultTemplates();
		return Subsystem;
	}
}

// ---------------------------------------------------------------------------
// 1. A generated quest becomes a UUWQuest that carries its content across.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWQuestBridge_MakeRuntimeQuestTest,
	"UEWorlds.Progression.QuestBridge.MakeRuntimeQuest",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWQuestBridge_MakeRuntimeQuestTest::RunTest(const FString& Parameters)
{
	UUWQuestGenSubsystem* Generator = UWQuestBridgeTest::MakeGenerator();
	TestNotNull(TEXT("Generator"), Generator);
	if (!Generator) { return false; }

	const FUWGenQuest Gen = Generator->GenerateQuest(
		FName(TEXT("Kill")), UWQuestBridgeTest::MakeContext(4242));
	TestTrue(TEXT("Generated quest is valid"), Gen.IsValid());
	if (!Gen.IsValid()) { return false; }

	UUWQuest* Runtime = Generator->MakeRuntimeQuest(Gen, Generator);
	TestNotNull(TEXT("MakeRuntimeQuest returns a quest"), Runtime);
	if (!Runtime) { return false; }

	TestEqual(TEXT("QuestID carried across"), Runtime->QuestID, Gen.QuestID);
	TestEqual(TEXT("Title becomes DisplayName"), Runtime->DisplayName.ToString(), Gen.Title);
	TestEqual(TEXT("Description carried across"), Runtime->Description.ToString(), Gen.Description);
	TestEqual(TEXT("Objectives carried across"), Runtime->Objectives.Num(), Gen.Objectives.Num());
	TestEqual(TEXT("XP reward carried across"), Runtime->Rewards.Experience, Gen.XPReward);
	TestEqual(TEXT("Currency reward carried across"), Runtime->Rewards.Currency, Gen.CurrencyReward);
	TestTrue(TEXT("Difficulty is in the 1..5 band"),
		Runtime->Difficulty >= 1 && Runtime->Difficulty <= 5);

	// The motif has to survive as a tag, or quest UI and FlowGraph conditions
	// cannot tell a generated kill quest from a generated escort quest.
	TestTrue(TEXT("Motif is carried through as a gameplay tag"),
		Runtime->QuestTags.HasTag(UWTags::QuestMotif_Kill));

	// Negative control: an empty FUWGenQuest is not a quest, and must not
	// silently produce an empty one.
	const FUWGenQuest Empty;
	TestNull(TEXT("An invalid generated quest produces no runtime quest"),
		Generator->MakeRuntimeQuest(Empty, Generator));

	return true;
}

// ---------------------------------------------------------------------------
// 2. The bridge actually lands the quest in the runtime the UI reads.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWQuestBridge_AcceptsIntoQuestComponentTest,
	"UEWorlds.Progression.QuestBridge.AcceptsIntoQuestComponent",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWQuestBridge_AcceptsIntoQuestComponentTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("TestWorld"), TestWorld);
	if (!TestWorld) { return false; }

	bool bResult = true;
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Owner = TestWorld->SpawnActor<AActor>(SpawnParams);
		TestNotNull(TEXT("Owner actor"), Owner);

		UUWQuestComponent* QuestComponent = nullptr;
		if (Owner)
		{
			QuestComponent = NewObject<UUWQuestComponent>(Owner);
			QuestComponent->RegisterComponent();
		}
		TestNotNull(TEXT("Quest component"), QuestComponent);

		UUWQuestGenSubsystem* Generator = UWQuestBridgeTest::MakeGenerator();
		TestNotNull(TEXT("Generator"), Generator);

		if (QuestComponent && Generator)
		{
			TestEqual(TEXT("Component starts with no active quests"),
				QuestComponent->GetActiveQuestCount(), 0);

			const FUWGenQuest Gen = Generator->GenerateQuest(
				FName(TEXT("Gather")), UWQuestBridgeTest::MakeContext(7));
			TestTrue(TEXT("Generated quest is valid"), Gen.IsValid());

			const bool bAccepted = Generator->InstantiateInQuestComponent(Gen, QuestComponent);
			TestTrue(TEXT("Quest component accepted the generated quest"), bAccepted);
			TestEqual(TEXT("Component now holds exactly one active quest"),
				QuestComponent->GetActiveQuestCount(), 1);

			const TArray<FUWQuestInstance> Active = QuestComponent->GetActiveQuests();
			if (Active.Num() == 1 && Active[0].Quest)
			{
				TestEqual(TEXT("The active quest is the generated one"),
					Active[0].Quest->QuestID, Gen.QuestID);
				TestEqual(TEXT("The active quest is in the Active state"),
					static_cast<int32>(Active[0].State), static_cast<int32>(EUWQuestState::Active));
				TestTrue(TEXT("IsQuestActive agrees"),
					QuestComponent->IsQuestActive(Active[0].Quest));
			}
			else
			{
				AddError(TEXT("Expected exactly one active quest instance with a valid quest"));
			}

			// Negative control 1: no component means no acceptance, and no crash.
			TestFalse(TEXT("A null quest component is refused"),
				Generator->InstantiateInQuestComponent(Gen, nullptr));

			// Negative control 2: an invalid quest must not be accepted either —
			// otherwise the "one active quest" check above proves nothing about
			// the content that was handed over.
			const FUWGenQuest Empty;
			TestFalse(TEXT("An invalid generated quest is refused"),
				Generator->InstantiateInQuestComponent(Empty, QuestComponent));
			TestEqual(TEXT("Refusals did not change the active quest count"),
				QuestComponent->GetActiveQuestCount(), 1);
		}
	}

	TestWorld->DestroyWorld(false);
	return bResult;
}

// ---------------------------------------------------------------------------
// 3. Quest-by-ID lookup — the call the job system was missing.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWQuestBridge_FindByIDTest,
	"UEWorlds.Progression.QuestBridge.FindByID",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWQuestBridge_FindByIDTest::RunTest(const FString& Parameters)
{
	// A deliberately unlikely ID: the loaded-object scan walks every UUWQuest in
	// memory, including any another test happens to have left behind.
	const FName UniqueID(TEXT("UWQuestBridgeTest_FindByID_Fixture"));

	UUWQuest* Fixture = NewObject<UUWQuest>();
	TestNotNull(TEXT("Fixture quest"), Fixture);
	if (!Fixture) { return false; }
	Fixture->QuestID = UniqueID;
	Fixture->DisplayName = FText::FromString(TEXT("Fixture"));

	TestTrue(TEXT("A loaded quest is found by its QuestID"),
		UUWQuest::FindByID(UniqueID) == Fixture);

	// Negative controls: the lookup must be able to say "no".
	TestNull(TEXT("NAME_None resolves to nothing"), UUWQuest::FindByID(NAME_None));
	TestNull(TEXT("An unknown ID resolves to nothing"),
		UUWQuest::FindByID(FName(TEXT("UWQuestBridgeTest_NoSuchQuestAnywhere"))));

	// And it must match on QuestID, not on the object's name.
	TestNull(TEXT("The object's own name is not treated as its QuestID"),
		UUWQuest::FindByID(Fixture->GetFName()));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
