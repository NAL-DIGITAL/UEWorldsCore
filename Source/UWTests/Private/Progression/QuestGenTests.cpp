// Copyright NALWorlds Team. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "QuestGen/UWQuestGenSubsystem.h"
#include "QuestGen/UWQuestGrammarTypes.h"
#include "QuestGen/UWQuestObjectiveAssembler.h"
#include "QuestGen/UWQuestTemplateLibrary.h"
#include "Text/UWProceduralText.h"
#include "Engine/GameInstance.h"

// ---------------------------------------------------------------------------
// 1. Tracery expansion of a simple grammar:
//    "#hero# saved #villain#" should produce "Aria saved the Dragon"
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWQuestGen_TraceryBasicExpansionTest,
	"UEWorlds.Progression.QuestGen.Tracery.BasicExpansion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWQuestGen_TraceryBasicExpansionTest::RunTest(const FString& Parameters)
{
	UUWProceduralText* Expander = NewObject<UUWProceduralText>();
	TestNotNull(TEXT("Expander must be constructed"), Expander);

	FUWGrammar G;
	G.GrammarID = FName(TEXT("HeroSagaTest"));
	G.StartSymbol = TEXT("origin");

	{
		FUWGrammarRule Origin;
		Origin.Symbol = FName(TEXT("origin"));
		Origin.Expansions.Add(TEXT("#hero# saved #villain#"));
		G.Rules.Add(MoveTemp(Origin));
	}
	{
		FUWGrammarRule Hero;
		Hero.Symbol = FName(TEXT("hero"));
		Hero.Expansions.Add(TEXT("Aria"));
		G.Rules.Add(MoveTemp(Hero));
	}
	{
		FUWGrammarRule Villain;
		Villain.Symbol = FName(TEXT("villain"));
		Villain.Expansions.Add(TEXT("the Dragon"));
		G.Rules.Add(MoveTemp(Villain));
	}

	// Deterministic seed for reproducibility.
	Expander->SetRandomSeed(1234);
	const FString Result = Expander->ExpandSymbol(FName(TEXT("origin")), G);
	TestEqual(TEXT("Should expand to 'Aria saved the Dragon'"), Result, FString(TEXT("Aria saved the Dragon")));

	// Modifiers: capitalize, plural, a/an.
	TestEqual(TEXT("Capitalize"), UUWProceduralText::Capitalize(TEXT("wolf")), FString(TEXT("Wolf")));
	TestEqual(TEXT("Pluralize wolf -> wolves"), UUWProceduralText::Pluralize(TEXT("wolf")), FString(TEXT("wolves")));
	TestEqual(TEXT("Pluralize knife -> knives"), UUWProceduralText::Pluralize(TEXT("knife")), FString(TEXT("knives")));
	TestEqual(TEXT("Pluralize city -> cities"), UUWProceduralText::Pluralize(TEXT("city")), FString(TEXT("cities")));
	TestEqual(TEXT("Pluralize box -> boxes"), UUWProceduralText::Pluralize(TEXT("box")), FString(TEXT("boxes")));
	TestEqual(TEXT("Pluralize sword -> swords"), UUWProceduralText::Pluralize(TEXT("sword")), FString(TEXT("swords")));
	TestEqual(TEXT("Article a apple -> an apple"), UUWProceduralText::ArticleA(TEXT("apple")), FString(TEXT("an apple")));
	TestEqual(TEXT("Article a sword -> a sword"), UUWProceduralText::ArticleA(TEXT("sword")), FString(TEXT("a sword")));

	return true;
}

// ---------------------------------------------------------------------------
// 2. Modifiers chained via #symbol.mod1.mod2#
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWQuestGen_TraceryModifiersTest,
	"UEWorlds.Progression.QuestGen.Tracery.Modifiers",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWQuestGen_TraceryModifiersTest::RunTest(const FString& Parameters)
{
	UUWProceduralText* Expander = NewObject<UUWProceduralText>();
	FUWGrammar G;
	G.StartSymbol = TEXT("title");
	{
		FUWGrammarRule Title;
		Title.Symbol = FName(TEXT("title"));
		Title.Expansions.Add(TEXT("Slay the #enemy.s.capitalize#"));
		G.Rules.Add(MoveTemp(Title));
	}
	{
		FUWGrammarRule Enemy;
		Enemy.Symbol = FName(TEXT("enemy"));
		Enemy.Expansions.Add(TEXT("wolf"));
		G.Rules.Add(MoveTemp(Enemy));
	}

	Expander->SetRandomSeed(7);
	const FString Result = Expander->ExpandSymbol(FName(TEXT("title")), G);
	TestEqual(TEXT("Modifier chain s.capitalize"), Result, FString(TEXT("Slay the Wolves")));
	return true;
}

// ---------------------------------------------------------------------------
// 3. Generate 100 quests in a row — all must have valid unique IDs and
//    non-empty objectives.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWQuestGen_GenerateHundredQuestsTest,
	"UEWorlds.Progression.QuestGen.Subsystem.GenerateHundred",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWQuestGen_GenerateHundredQuestsTest::RunTest(const FString& Parameters)
{
	// Build subsystem in isolation (avoid needing a GameInstance).
	// A UGameInstanceSubsystem may only be outered to a UGameInstance; the
	// transient package trips an ensure that fires once per session, so these
	// tests used to pass or fail depending on which of them ran first.
	UGameInstance* OwningInstance = NewObject<UGameInstance>(GetTransientPackage());
	UUWQuestGenSubsystem* Subsystem = NewObject<UUWQuestGenSubsystem>(OwningInstance);
	TestNotNull(TEXT("Subsystem ctor"), Subsystem);

	Subsystem->EnsureExpander();
	Subsystem->BuildDefaultTemplates();

	TestTrue(TEXT("Default templates were registered"), Subsystem->GetAllTemplates().Num() >= 5);

	const TArray<FName> Motifs = {
		FName(TEXT("Kill")),
		FName(TEXT("Gather")),
		FName(TEXT("Deliver")),
		FName(TEXT("Escort")),
		FName(TEXT("Investigate")),
	};

	FUWQuestGenerationContext Ctx;
	Ctx.PlayerLevel = 10;
	Ctx.AvailableEnemyTypes = { FName(TEXT("Wolf")), FName(TEXT("Goblin")), FName(TEXT("Spider")) };
	Ctx.AvailableItems      = { FName(TEXT("Herb")), FName(TEXT("Ore")), FName(TEXT("Pelt")) };
	Ctx.AvailableLocations  = { FName(TEXT("Forest")), FName(TEXT("Mountain")), FName(TEXT("Swamp")) };
	Ctx.WorldRegion = FName(TEXT("StarterValley"));

	TSet<FName> SeenIDs;
	for (int32 i = 0; i < 100; ++i)
	{
		Ctx.RandomSeed = 1000 + i; // unique seed per iteration -> unique deterministic ID
		const FName Motif = Motifs[i % Motifs.Num()];
		const FUWGenQuest Q = Subsystem->GenerateQuest(Motif, Ctx);

		TestTrue(*FString::Printf(TEXT("Quest %d has valid ID"), i), !Q.QuestID.IsNone());
		TestTrue(*FString::Printf(TEXT("Quest %d has objectives"), i), Q.Objectives.Num() > 0);
		TestFalse(*FString::Printf(TEXT("Quest %d ID is unique"), i), SeenIDs.Contains(Q.QuestID));
		TestFalse(*FString::Printf(TEXT("Quest %d title non-empty"), i), Q.Title.IsEmpty());
		TestFalse(*FString::Printf(TEXT("Quest %d description non-empty"), i), Q.Description.IsEmpty());
		TestTrue(*FString::Printf(TEXT("Quest %d objective count >= 1"), i), Q.Objectives[0].RequiredCount >= 1);

		SeenIDs.Add(Q.QuestID);
	}
	TestEqual(TEXT("100 unique quest IDs were produced"), SeenIDs.Num(), 100);

	return true;
}

// ---------------------------------------------------------------------------
// 4. Deterministic generation: same seed -> same output
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWQuestGen_DeterministicSeedTest,
	"UEWorlds.Progression.QuestGen.Subsystem.DeterministicSeed",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWQuestGen_DeterministicSeedTest::RunTest(const FString& Parameters)
{
	// A UGameInstanceSubsystem may only be outered to a UGameInstance; the
	// transient package trips an ensure that fires once per session, so these
	// tests used to pass or fail depending on which of them ran first.
	UGameInstance* OwningInstance = NewObject<UGameInstance>(GetTransientPackage());
	UUWQuestGenSubsystem* Subsystem = NewObject<UUWQuestGenSubsystem>(OwningInstance);
	Subsystem->EnsureExpander();
	Subsystem->BuildDefaultTemplates();

	FUWQuestGenerationContext Ctx;
	Ctx.RandomSeed = 42;
	Ctx.AvailableEnemyTypes = { FName(TEXT("Wolf")), FName(TEXT("Goblin")) };
	Ctx.AvailableItems      = { FName(TEXT("Herb")), FName(TEXT("Ore")) };
	Ctx.AvailableLocations  = { FName(TEXT("Forest")), FName(TEXT("Mountain")) };
	Ctx.PlayerLevel = 5;

	const FUWGenQuest A = Subsystem->GenerateQuest(FName(TEXT("Kill")), Ctx);
	const FUWGenQuest B = Subsystem->GenerateQuest(FName(TEXT("Kill")), Ctx);

	TestEqual(TEXT("Same seed -> same QuestID"), A.QuestID, B.QuestID);
	TestEqual(TEXT("Same seed -> same Title"), A.Title, B.Title);
	TestEqual(TEXT("Same seed -> same Description"), A.Description, B.Description);

	return true;
}

// ---------------------------------------------------------------------------
// 5. Objective assembler smoke test
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWQuestGen_ObjectiveAssemblerTest,
	"UEWorlds.Progression.QuestGen.Assembler.Basic",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWQuestGen_ObjectiveAssemblerTest::RunTest(const FString& Parameters)
{
	const FUWQuestObjective Kill = UUWQuestObjectiveAssembler::BuildKillObjective(
		FName(TEXT("UW.Unit.Wolf")), 5, FGameplayTag());
	TestEqual(TEXT("Kill type"), Kill.Type, EUWObjectiveType::Kill);
	TestEqual(TEXT("Kill count"), Kill.RequiredCount, 5);
	TestFalse(TEXT("Kill ID non-empty"), Kill.ObjectiveID.IsNone());

	const FUWQuestObjective Gather = UUWQuestObjectiveAssembler::BuildGatherObjective(
		FName(TEXT("UW.Item.Herb")), 10);
	TestEqual(TEXT("Gather type"), Gather.Type, EUWObjectiveType::Collect);
	TestEqual(TEXT("Gather count"), Gather.RequiredCount, 10);

	const FUWQuestObjective Defend = UUWQuestObjectiveAssembler::BuildDefendObjective(nullptr, 30.0f);
	TestEqual(TEXT("Defend type"), Defend.Type, EUWObjectiveType::Survive);
	TestEqual(TEXT("Defend TimeLimit"), Defend.TimeLimit, 30.0f);

	// Counts clamped to >= 1
	const FUWQuestObjective Zero = UUWQuestObjectiveAssembler::BuildKillObjective(FName(TEXT("X")), 0, FGameplayTag());
	TestEqual(TEXT("Zero count clamps to 1"), Zero.RequiredCount, 1);

	return true;
}

// ---------------------------------------------------------------------------
// 6. Template library motif & difficulty lookup
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWQuestGen_TemplateLibraryTest,
	"UEWorlds.Progression.QuestGen.Library.Lookup",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWQuestGen_TemplateLibraryTest::RunTest(const FString& Parameters)
{
	UUWQuestTemplateLibrary* Lib = NewObject<UUWQuestTemplateLibrary>();

	FUWQuestGenTemplate A;
	A.TemplateID = FName(TEXT("HuntWolves"));
	A.Motif      = FName(TEXT("Kill"));
	Lib->AddTemplate(A);

	FUWQuestGenTemplate B;
	B.TemplateID = FName(TEXT("CollectHerbs"));
	B.Motif      = FName(TEXT("Gather"));
	Lib->AddTemplate(B);

	FUWQuestGenTemplate Out;
	TestTrue(TEXT("Find by motif Kill"), Lib->GetTemplateByMotif(FName(TEXT("Kill")), Out));
	TestEqual(TEXT("Right template returned"), Out.TemplateID, FName(TEXT("HuntWolves")));
	TestFalse(TEXT("Unknown motif returns false"), Lib->GetTemplateByMotif(FName(TEXT("Nonexistent")), Out));

	const int32 Removed = Lib->RemoveTemplate(FName(TEXT("HuntWolves")));
	TestEqual(TEXT("Remove returns 1"), Removed, 1);
	TestFalse(TEXT("Removed motif no longer found"), Lib->GetTemplateByMotif(FName(TEXT("Kill")), Out));

	// JSON loading.
	const FString Json = FString(TEXT("{"))
		+ TEXT("\"templates\":[{")
		+ TEXT("\"templateID\":\"FromJson\",")
		+ TEXT("\"motif\":\"Investigate\",")
		+ TEXT("\"minObjectiveCount\":2,")
		+ TEXT("\"maxObjectiveCount\":4,")
		+ TEXT("\"narrativeGrammar\":[")
		+ TEXT("{\"symbol\":\"title\",\"expansions\":[\"A Mystery\"]},")
		+ TEXT("{\"symbol\":\"description\",\"expansions\":[\"Solve the mystery.\"]}")
		+ TEXT("]")
		+ TEXT("}]")
		+ TEXT("}");
	TestTrue(TEXT("LoadFromJsonString succeeds"), Lib->LoadFromJsonString(Json));
	TestTrue(TEXT("Loaded template available"), Lib->GetTemplateByMotif(FName(TEXT("Investigate")), Out));
	TestEqual(TEXT("Loaded template ID"), Out.TemplateID, FName(TEXT("FromJson")));
	TestEqual(TEXT("Loaded template MinCount"), Out.MinObjectiveCount, 2);
	TestEqual(TEXT("Loaded template grammar rule count"), Out.NarrativeGrammar.Num(), 2);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
