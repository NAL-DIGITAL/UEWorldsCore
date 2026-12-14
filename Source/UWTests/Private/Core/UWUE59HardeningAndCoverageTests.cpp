// Copyright NALWorlds Team. All Rights Reserved.
//
// UE 5.9 Hardening, Schema Evolution, Decoupling & Zero-Coverage Module Tests:
// - Preemptive Lua bytecode instruction quota (stops infinite loops in ms, not seconds)
// - Signal dispatch chain budget (bounds exponential DAG fan-out)
// - WorldSerializer SchemaVersion migration & logical uw:* primitive aliases
// - UWEcoSim, UWMacroEconomy, UWAvatarUI baseline coverage
// - UWAutoLabel <-> UWVisionTagger IModularFeature decoupling verification

#include "Misc/AutomationTest.h"
#include "Core/UWLuaState.h"
#include "Core/UWSignalDepth.h"
#include "Core/UWSimulationTags.h"
#include "Creator/UWWorldFormat.h"
#include "Creator/UWWorldSerializer.h"
#include "Stages/UWVisionLocalAdapter.h"
#include "UWEcoSimSubsystem.h"
#include "UWMacroEconomySubsystem.h"
#include "AvatarUI/UWAvatarCustomizerWidget.h"
#include "Engine/World.h"
#include "Features/IModularFeatures.h"
#include "GameplayTagContainer.h"
#include "HAL/PlatformTime.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

// ============================================================================
// 1. Preemptive Lua CPU Instruction Quota (stops `while true do end` in ms)
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWLuaInstructionQuotaTest,
	"UEWorlds.Core.LuaInstructionQuota",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUWLuaInstructionQuotaTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UUWLuaState> LuaState(NewObject<UUWLuaState>(GetTransientPackage()));
	TestNotNull(TEXT("UUWLuaState created"), LuaState.Get());
	if (!LuaState.IsValid())
	{
		return false;
	}

	LuaState->MaxExecutionTime = 10.0f; // Wall-clock timeout intentionally long
	LuaState->MaxInstructionsPerExecution = 5000;
	LuaState->GetLuaState(nullptr);

	const double StartTime = FPlatformTime::Seconds();
	AddExpectedError(TEXT("CPU instruction quota exceeded"), EAutomationExpectedErrorFlags::Contains, 1);
	FString OutError;
	const bool bOk = LuaState->ExecuteLuaString(TEXT("while true do end"), OutError);
	const double Elapsed = FPlatformTime::Seconds() - StartTime;

	TestFalse(TEXT("Infinite loop must fail execution"), bOk);
	TestTrue(TEXT("Error must cite CPU instruction quota"),
		OutError.Contains(TEXT("CPU instruction quota exceeded")));
	TestTrue(TEXT("Infinite loop aborted rapidly (< 1.0s, not 10s wall timeout)"),
		Elapsed < 1.0);

	// Verify a legitimate script still succeeds after quota abort
	FString OkError;
	const bool bLegitOk = LuaState->ExecuteLuaString(TEXT("local x = 0; for i = 1, 20 do x = x + i end"), OkError);
	TestTrue(TEXT("Legitimate script executes cleanly after quota reset"), bLegitOk);
	TestTrue(TEXT("Legitimate script has empty error"), OkError.IsEmpty());

	return true;
}

// ============================================================================
// 2. Signal Dispatch Chain Budget (bounds DAG fan-out & resets cleanly)
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWSignalDispatchBudgetTest,
	"UEWorlds.Core.SignalDispatchBudget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUWSignalDispatchBudgetTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Dispatch count starts at 0"), UWSignal::GetDispatchCount(), 0);
	TestEqual(TEXT("MaxDispatchesPerChain is 1000"), UWSignal::MaxDispatchesPerChain, 1000);

	{
		UWSignal::FDepthGuard OuterGuard;
		TestEqual(TEXT("Depth is 1 inside outer guard"), UWSignal::GetDepth(), 1);
		UWSignal::GetDispatchCount() = 42;

		{
			UWSignal::FDepthGuard InnerGuard;
			TestEqual(TEXT("Depth is 2 inside inner guard"), UWSignal::GetDepth(), 2);
			// Inner guard must NOT reset the shared chain dispatch counter
			TestEqual(TEXT("Dispatch count preserved across nested guard"), UWSignal::GetDispatchCount(), 42);
			UWSignal::GetDispatchCount() = UWSignal::MaxDispatchesPerChain;
		}

		// Still inside outer frame -> counter stays at cap until outermost unwinds
		TestEqual(TEXT("Dispatch count preserved until outermost unwind"), UWSignal::GetDispatchCount(), UWSignal::MaxDispatchesPerChain);
	}

	TestEqual(TEXT("Depth restored to 0 after outermost unwind"), UWSignal::GetDepth(), 0);
	TestEqual(TEXT("Dispatch count reset to 0 after outermost unwind"), UWSignal::GetDispatchCount(), 0);
	return true;
}

// ============================================================================
// 3. WorldSerializer SchemaVersion Migration & Logical uw:* Aliases
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWWorldSchemaMigrationAndAliasesTest,
	"UEWorlds.Creator.SchemaMigrationAndAliases",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUWWorldSchemaMigrationAndAliasesTest::RunTest(const FString& Parameters)
{
	// Logical alias resolution (case-insensitive)
	TestEqual(TEXT("uw:door resolves to /Script/UWObjects.UWDoor"),
		UUWWorldSerializer::ResolveClassPath(TEXT("uw:door")),
		FString(TEXT("/Script/UWObjects.UWDoor")));
	TestEqual(TEXT("UW:SWITCH resolves case-insensitively"),
		UUWWorldSerializer::ResolveClassPath(TEXT("UW:SWITCH")),
		FString(TEXT("/Script/UWObjects.UWSwitch")));
	TestEqual(TEXT("uw:campfire resolves to /Script/UWGameplay.UWCampfire"),
		UUWWorldSerializer::ResolveClassPath(TEXT("uw:campfire")),
		FString(TEXT("/Script/UWGameplay.UWCampfire")));

	// Reverse lookup
	TestEqual(TEXT("Reverse lookup for UWDoor returns uw:door"),
		UUWWorldSerializer::GetLogicalAliasForClassPath(TEXT("/Script/UWObjects.UWDoor")),
		FString(TEXT("uw:door")));

	// Legacy /Script/UEWorldsGameplay.* migration
	FUWWorldDocument LegacyDoc;
	LegacyDoc.Metadata.WorldName = TEXT("LegacyTestWorld");
	LegacyDoc.Metadata.SchemaVersion = 1;
	FUWActorRecord LegacyActor;
	LegacyActor.ActorID = TEXT("door_1");
	LegacyActor.ClassPath = TEXT("/Script/UEWorldsGameplay.UWDoor");
	LegacyDoc.Actors.Add(LegacyActor);

	const bool bMigrated = UUWWorldSerializer::MigrateDocument(LegacyDoc);
	TestTrue(TEXT("MigrateDocument reports modification for v1 doc"), bMigrated);
	TestEqual(TEXT("SchemaVersion upgraded to CURRENT_SCHEMA_VERSION"),
		LegacyDoc.Metadata.SchemaVersion, UWWorldFormat::CURRENT_SCHEMA_VERSION);
	TestEqual(TEXT("Legacy UEWorldsGameplay path redirected to UWObjects"),
		LegacyDoc.Actors[0].ClassPath, FString(TEXT("/Script/UWObjects.UWDoor")));

	// Idempotency: migrating v2 doc again is a no-op
	TestFalse(TEXT("MigrateDocument is idempotent on v2 doc"), UUWWorldSerializer::MigrateDocument(LegacyDoc));

	// JsonToDocument automatically migrates legacy JSON lacking schemaVersion
	const FString LegacyJson = TEXT(R"({"metadata":{"worldName":"OldJson","formatVersion":1,"schemaVersion":0},"actors":[{"actorID":"sw1","classPath":"/Script/UEWorldsGameplay.UWSwitch"}]})");
	FUWWorldDocument Parsed;
	TestTrue(TEXT("JsonToDocument parses legacy JSON"), UUWWorldSerializer::JsonToDocument(LegacyJson, Parsed));
	TestEqual(TEXT("Parsed doc auto-migrated to v2"), Parsed.Metadata.SchemaVersion, UWWorldFormat::CURRENT_SCHEMA_VERSION);
	TestEqual(TEXT("Parsed actor class redirected"), Parsed.Actors[0].ClassPath, FString(TEXT("/Script/UWObjects.UWSwitch")));

	return true;
}

// ============================================================================
// 4. UWEcoSim Baseline Coverage (closes 0-coverage gap)
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWEcoSimBaselineTest,
	"UEWorlds.EcoSim.SeedAndModifyPopulation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUWEcoSimBaselineTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("EcoSimTestWorld")));
	TestNotNull(TEXT("TestWorld created"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}
	TestWorld->InitializeActorsForPlay(FURL());

	UUWEcoSimSubsystem* Eco = TestWorld->GetSubsystem<UUWEcoSimSubsystem>();
	TestNotNull(TEXT("UUWEcoSimSubsystem exists"), Eco);
	if (Eco)
	{
		const FIntVector Chunk(1, 2, 0);
		const FGameplayTag BiomeTag = UWTags::Biome_Forest.GetTag();
		const FGameplayTag SpeciesTag = UWTags::Species_Wolf.GetTag();

		Eco->SeedChunk(Chunk, BiomeTag, SpeciesTag, 25.0f);
		TestEqual(TEXT("Seeded population is 25"), Eco->GetPopulation(Chunk, SpeciesTag), 25.0f);

		Eco->ModifyPopulation(Chunk, SpeciesTag, -5.0f);
		TestEqual(TEXT("Population decreased to 20"), Eco->GetPopulation(Chunk, SpeciesTag), 20.0f);

		Eco->ModifyPopulation(Chunk, SpeciesTag, -100.0f);
		TestEqual(TEXT("Population clamps cleanly at 0"), Eco->GetPopulation(Chunk, SpeciesTag), 0.0f);

		TArray<FUWChunkPopulation> Chunks;
		Eco->GetAllChunks(Chunks);
		TestEqual(TEXT("Exactly 1 chunk tracked"), Chunks.Num(), 1);
	}

	TestWorld->DestroyWorld(false);
	return true;
}

// ============================================================================
// 5. UWMacroEconomy Baseline Coverage (closes 0-coverage gap)
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWMacroEconomyBaselineTest,
	"UEWorlds.MacroEconomy.SupplyAndSnapshot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUWMacroEconomyBaselineTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, FName(TEXT("MacroEconTestWorld")));
	TestNotNull(TEXT("TestWorld created"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}
	TestWorld->InitializeActorsForPlay(FURL());

	UUWMacroEconomySubsystem* Econ = TestWorld->GetSubsystem<UUWMacroEconomySubsystem>();
	TestNotNull(TEXT("UUWMacroEconomySubsystem exists"), Econ);
	if (Econ)
	{
		const FGameplayTag GoodTag = UWTags::Goods_Food.GetTag();
		Econ->AddSupply(GoodTag, 100.0f);
		TestEqual(TEXT("Supply updated to 100"), Econ->GetSupply(GoodTag), 100.0f);

		Econ->AddSupply(GoodTag, 50.0f);
		TestEqual(TEXT("Supply accumulated to 150"), Econ->GetSupply(GoodTag), 150.0f);

		TArray<FUWMarketSnapshot> Snapshot;
		Econ->GetMarketSnapshot(Snapshot);
		TestTrue(TEXT("Market snapshot returns non-negative count"), Snapshot.Num() >= 0);
	}

	TestWorld->DestroyWorld(false);
	return true;
}

// ============================================================================
// 6. UWAvatarUI Baseline Coverage (closes 0-coverage gap)
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWAvatarUIBaselineTest,
	"UEWorlds.AvatarUI.ClassAndProfileContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUWAvatarUIBaselineTest::RunTest(const FString& Parameters)
{
	UClass* WidgetClass = UUWAvatarCustomizerWidget::StaticClass();
	TestNotNull(TEXT("UUWAvatarCustomizerWidget::StaticClass() valid"), WidgetClass);
	if (!WidgetClass)
	{
		return false;
	}

	TestTrue(TEXT("UUWAvatarCustomizerWidget derives from UUserWidget"), WidgetClass->IsChildOf(UUserWidget::StaticClass()));
	TestNotNull(TEXT("SetProfile UFUNCTION exposed"), WidgetClass->FindFunctionByName(TEXT("SetProfile")));
	TestNotNull(TEXT("GetCurrentProfile UFUNCTION exposed"), WidgetClass->FindFunctionByName(TEXT("GetCurrentProfile")));
	TestNotNull(TEXT("RevertChanges UFUNCTION exposed"), WidgetClass->FindFunctionByName(TEXT("RevertChanges")));
	return true;
}

// ============================================================================
// 7. UWAutoLabel <-> UWVisionTagger IModularFeature Decoupling Verification
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWAutoLabelModularFeatureTest,
	"UEWorlds.AutoLabel.ModularFeatureDecoupling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUWAutoLabelModularFeatureTest::RunTest(const FString& Parameters)
{
	const FName FeatureName = IUWLocalVisionClassifierFeature::GetModularFeatureName();
	TestEqual(TEXT("Modular feature name is UWLocalVisionClassifier"), FeatureName, FName(TEXT("UWLocalVisionClassifier")));

	// In full NALWorldsEditor (where UWVisionTagger is enabled), the provider must be registered cleanly.
	const bool bAvailable = IModularFeatures::Get().IsModularFeatureAvailable(FeatureName);
	TestTrue(TEXT("UWVisionTagger registered IUWLocalVisionClassifierFeature"), bAvailable);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
