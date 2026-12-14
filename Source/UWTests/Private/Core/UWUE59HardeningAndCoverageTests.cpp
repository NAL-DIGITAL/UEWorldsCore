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
#include "Core/UWLuaContextProvider.h"
#include "Core/UWSignalDepth.h"
#include "Core/UWSimulationTags.h"
#include "Core/UWStyleBible.h"
#include "Creator/UWWorldFormat.h"
#include "Creator/UWWorldSerializer.h"
#include "../E2E/UWBuildWorldHelpers.h"
#include "Stages/UWVisionLocalAdapter.h"
#include "UWEcoSimSubsystem.h"
#include "UWMacroEconomySubsystem.h"
#include "AvatarUI/UWAvatarCustomizerWidget.h"
#include "Engine/World.h"
#include "Features/IModularFeatures.h"
#include "GameplayTagContainer.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"
#if WITH_EDITOR
#include "UWCreatorToolset.h"
#endif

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

// ============================================================================
// 8. Deterministic Replay PRNG in UWLuaState (uw.seed + uw.random)
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWLuaDeterministicRngTest,
	"UEWorlds.Core.LuaDeterministicRng",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUWLuaDeterministicRngTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UUWLuaState> LuaA(NewObject<UUWLuaState>(GetTransientPackage()));
	TStrongObjectPtr<UUWLuaState> LuaB(NewObject<UUWLuaState>(GetTransientPackage()));
	LuaA->GetLuaState(nullptr);
	LuaB->GetLuaState(nullptr);

	const FString Script = TEXT(
		"uw.seed(424242)\n"
		"local a1, a2, a3 = uw.random(0, 1000), uw.random(0, 1000), uw.random(0, 1000)\n"
		"uw.seed(424242)\n"
		"local b1, b2, b3 = uw.random(0, 1000), uw.random(0, 1000), uw.random(0, 1000)\n"
		"assert(a1 == b1 and a2 == b2 and a3 == b3, 'deterministic sequence mismatch')\n"
		"uw.seed(999999)\n"
		"local c1 = uw.random(0, 1000)\n"
		"assert(c1 ~= a1, 'different seed should diverge')\n"
	);

	FString ErrA, ErrB;
	TestTrue(TEXT("VM A deterministic RNG script passed"), LuaA->ExecuteLuaString(Script, ErrA));
	TestTrue(TEXT("VM B deterministic RNG script passed"), LuaB->ExecuteLuaString(Script, ErrB));
	TestTrue(TEXT("API Reference documents uw.seed"), UUWLuaContextProvider::GetAPIReference().Contains(TEXT("uw.seed")));
	return true;
}

// ============================================================================
// 9. World Style Bible JSON Round-Trip & Prompt Injection
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWStyleBibleRoundTripTest,
	"UEWorlds.Creator.StyleBiblePromptAndRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUWStyleBibleRoundTripTest::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	Doc.Metadata.WorldName = TEXT("ScrapyardArena");
	Doc.Metadata.StyleBible.Theme = TEXT("Brutalist desert scrapyard at golden hour");
	Doc.Metadata.StyleBible.LightingPreset = TEXT("GoldenHour");
	Doc.Metadata.StyleBible.PaletteKeywords = { TEXT("Rust"), TEXT("Sandstone"), TEXT("TealAccent") };
	Doc.Metadata.StyleBible.AllowedAssetPacks = { TEXT("JankYardCore"), TEXT("IndustrialKit") };
	Doc.Metadata.StyleBible.GuidanceNotes = TEXT("Keep silhouettes chunky and readable; avoid neon cyber props.");

	const FString Json = UUWWorldSerializer::DocumentToJson(Doc);
	FUWWorldDocument Loaded;
	TestTrue(TEXT("StyleBible document round-trips through JSON"), UUWWorldSerializer::JsonToDocument(Json, Loaded));
	TestEqual(TEXT("Theme preserved"), Loaded.Metadata.StyleBible.Theme, Doc.Metadata.StyleBible.Theme);
	TestEqual(TEXT("LightingPreset preserved"), Loaded.Metadata.StyleBible.LightingPreset, Doc.Metadata.StyleBible.LightingPreset);
	TestEqual(TEXT("PaletteKeywords count preserved"), Loaded.Metadata.StyleBible.PaletteKeywords.Num(), 3);
	TestEqual(TEXT("AllowedAssetPacks count preserved"), Loaded.Metadata.StyleBible.AllowedAssetPacks.Num(), 2);

	const FString Prompt = Loaded.Metadata.StyleBible.FormatForPrompt();
	TestTrue(TEXT("Prompt contains Style Bible header"), Prompt.Contains(TEXT("World Style Bible")));
	TestTrue(TEXT("Prompt contains theme"), Prompt.Contains(TEXT("Brutalist desert scrapyard")));
	TestTrue(TEXT("Prompt contains palette"), Prompt.Contains(TEXT("Rust, Sandstone, TealAccent")));
	return true;
}

// ============================================================================
// 10. Cross-Platform RFC 6234 SHA-256 NIST Test Vectors (no Bcrypt.lib)
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWCrossPlatformSHA256Test,
	"UEWorlds.E2E.CrossPlatformSHA256Vectors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUWCrossPlatformSHA256Test::RunTest(const FString& Parameters)
{
	auto HashAscii = [](const char* Str) -> FString
	{
		TArray<uint8> Buf;
		const int32 Len = FCStringAnsi::Strlen(Str);
		Buf.Append(reinterpret_cast<const uint8*>(Str), Len);
		return UWComputeSHA256HexFromBuffer(Buf);
	};

	TestEqual(TEXT("SHA-256(\"\")"),
		HashAscii(""),
		FString(TEXT("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")));
	TestEqual(TEXT("SHA-256(\"abc\")"),
		HashAscii("abc"),
		FString(TEXT("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")));
	TestEqual(TEXT("SHA-256(448-bit NIST vector)"),
		HashAscii("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
		FString(TEXT("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1")));
	return true;
}

#if WITH_EDITOR
// ============================================================================
// 11. UE 5.9 Native MCP UWCreatorToolset Verification
// ============================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWCreatorToolsetNativeMCPTest,
	"UEWorlds.Creator.NativeMCPToolset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUWCreatorToolsetNativeMCPTest::RunTest(const FString& Parameters)
{
	// 1. Catalog of logical uw:* aliases exposed to UE 5.9 Native MCP
	const TArray<FUWPrimitiveAliasEntry> Aliases = UUWCreatorToolset::ListPrimitiveAliases();
	TestTrue(TEXT("ListPrimitiveAliases returns >= 20 stable aliases"), Aliases.Num() >= 20);

	const FUWPrimitiveAliasEntry DoorEntry = UUWCreatorToolset::ResolvePrimitiveAlias(TEXT("uw:door"));
	TestEqual(TEXT("ResolvePrimitiveAlias(uw:door) canonical path"), DoorEntry.CanonicalClassPath, FString(TEXT("/Script/UWObjects.UWDoor")));
	TestEqual(TEXT("ResolvePrimitiveAlias(uw:door) reverse alias"), DoorEntry.LogicalAlias, FString(TEXT("uw:door")));

	// 2. 3-axis taxonomy query
	const TArray<FString> BiomeTags = UUWCreatorToolset::QueryTaxonomyTags(TEXT("UW.Biome"));
	TestTrue(TEXT("QueryTaxonomyTags(UW.Biome) returns registered biome tags"), BiomeTags.Num() >= 5);

	// 3. ValidateWorldDocument catches missing endpoints and accepts valid schema-v2 docs
	const FString TempFile = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("UWCreatorToolset_TestWorld.uworld.json"));
	const FString ValidJson = TEXT(R"({"metadata":{"worldName":"McpSmoke","formatVersion":1,"schemaVersion":2},"actors":[{"actorID":"sw1","classPath":"uw:switch"},{"actorID":"dr1","classPath":"uw:door"}],"connections":[{"sourceActorID":"sw1","targetActorID":"dr1","signalName":"Activated"}]})");
	TestTrue(TEXT("Wrote temp valid world JSON"), FFileHelper::SaveStringToFile(ValidJson, *TempFile));

	const FUWWorldValidationReport ValidReport = UUWCreatorToolset::ValidateWorldDocument(TempFile);
	TestTrue(TEXT("Valid world passes ValidateWorldDocument"), ValidReport.bValid);
	TestEqual(TEXT("ActorCount is 2"), ValidReport.ActorCount, 2);
	TestEqual(TEXT("ConnectionCount is 1"), ValidReport.ConnectionCount, 1);

	const FString BrokenJson = TEXT(R"({"metadata":{"worldName":"Broken","formatVersion":1,"schemaVersion":2},"actors":[{"actorID":"sw1","classPath":"uw:nonexistent_alias"}],"connections":[{"sourceActorID":"sw1","targetActorID":"missing_target","signalName":"Activated"}]})");
	TestTrue(TEXT("Wrote temp broken world JSON"), FFileHelper::SaveStringToFile(BrokenJson, *TempFile));

	const FUWWorldValidationReport BrokenReport = UUWCreatorToolset::ValidateWorldDocument(TempFile);
	TestFalse(TEXT("Broken world fails ValidateWorldDocument"), BrokenReport.bValid);
	TestTrue(TEXT("Broken world reports >= 2 errors (unknown alias + missing target)"), BrokenReport.Errors.Num() >= 2);

	IFileManager::Get().Delete(*TempFile);
	return true;
}
#endif // WITH_EDITOR

#endif // WITH_DEV_AUTOMATION_TESTS
