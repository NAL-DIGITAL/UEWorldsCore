// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Creator/UWWorldFormat.h"
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWProgressiveLoader.h"

#if WITH_DEV_AUTOMATION_TESTS

// ============================================================================
// SpawnPriority JSON Round-Trip
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProgressiveSpawnPriorityRoundTrip,
	"UEWorlds.Creator.ProgressiveLoad.SpawnPriorityRoundTrip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProgressiveSpawnPriorityRoundTrip::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	Doc.Metadata.WorldName = TEXT("PriorityTest");

	FUWActorRecord Actor;
	Actor.ActorID = TEXT("Near_1");
	Actor.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
	Actor.Location = FVector(100.0, 0.0, 0.0);
	Actor.SpawnPriority = 150.0f;
	Doc.Actors.Add(Actor);

	// Serialize to JSON and back
	FString Json = UUWWorldSerializer::DocumentToJson(Doc);
	TestFalse(TEXT("JSON not empty"), Json.IsEmpty());

	FUWWorldDocument Parsed;
	bool bOk = UUWWorldSerializer::JsonToDocument(Json, Parsed);
	TestTrue(TEXT("Parsed successfully"), bOk);
	TestEqual(TEXT("Actor count"), Parsed.Actors.Num(), 1);

	if (Parsed.Actors.Num() > 0)
	{
		TestEqual(TEXT("SpawnPriority preserved"),
			Parsed.Actors[0].SpawnPriority, 150.0f);
	}

	return true;
}

// ============================================================================
// SpawnPriority Default Value
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProgressiveSpawnPriorityDefault,
	"UEWorlds.Creator.ProgressiveLoad.SpawnPriorityDefaultZero",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProgressiveSpawnPriorityDefault::RunTest(const FString& Parameters)
{
	FUWActorRecord Record;
	TestEqual(TEXT("Default SpawnPriority is 0"),
		Record.SpawnPriority, 0.0f);
	return true;
}

// ============================================================================
// Band Classification
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProgressiveBandClassification,
	"UEWorlds.Creator.ProgressiveLoad.BandClassification",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProgressiveBandClassification::RunTest(const FString& Parameters)
{
	// Band 0: <= 3000 (30m) or 0 (unknown)
	TestEqual(TEXT("Priority 0 -> Band 0"),
		UUWProgressiveLoader::GetBandForPriority(0.f), 0);
	TestEqual(TEXT("Priority -1 -> Band 0"),
		UUWProgressiveLoader::GetBandForPriority(-1.f), 0);
	TestEqual(TEXT("Priority 1500 -> Band 0"),
		UUWProgressiveLoader::GetBandForPriority(1500.f), 0);
	TestEqual(TEXT("Priority 3000 -> Band 0"),
		UUWProgressiveLoader::GetBandForPriority(3000.f), 0);

	// Band 1: 3000 < p <= 10000 (30-100m)
	TestEqual(TEXT("Priority 3001 -> Band 1"),
		UUWProgressiveLoader::GetBandForPriority(3001.f), 1);
	TestEqual(TEXT("Priority 10000 -> Band 1"),
		UUWProgressiveLoader::GetBandForPriority(10000.f), 1);

	// Band 2: 10000 < p <= 30000 (100-300m)
	TestEqual(TEXT("Priority 10001 -> Band 2"),
		UUWProgressiveLoader::GetBandForPriority(10001.f), 2);
	TestEqual(TEXT("Priority 30000 -> Band 2"),
		UUWProgressiveLoader::GetBandForPriority(30000.f), 2);

	// Band 3: > 30000 (300m+)
	TestEqual(TEXT("Priority 30001 -> Band 3"),
		UUWProgressiveLoader::GetBandForPriority(30001.f), 3);
	TestEqual(TEXT("Priority 100000 -> Band 3"),
		UUWProgressiveLoader::GetBandForPriority(100000.f), 3);

	return true;
}

// ============================================================================
// Document Sorting By SpawnPriority
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProgressiveSortByDistance,
	"UEWorlds.Creator.ProgressiveLoad.SortActorsByDistance",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProgressiveSortByDistance::RunTest(const FString& Parameters)
{
	// Build a document with actors at varying distances and a PlayerStart at origin
	FUWWorldDocument Doc;

	FUWActorRecord Spawn;
	Spawn.ActorID = TEXT("PlayerStart_0");
	Spawn.ClassPath = TEXT("/Script/Engine.PlayerStart");
	Spawn.Location = FVector(0.0, 0.0, 0.0);
	Doc.Actors.Add(Spawn);

	FUWActorRecord Far;
	Far.ActorID = TEXT("Far_1");
	Far.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
	Far.Location = FVector(50000.0, 0.0, 0.0); // 500m
	Doc.Actors.Add(Far);

	FUWActorRecord Near;
	Near.ActorID = TEXT("Near_1");
	Near.ClassPath = TEXT("/Script/UWObjects.UWDoor");
	Near.Location = FVector(500.0, 0.0, 0.0); // 5m
	Doc.Actors.Add(Near);

	FUWActorRecord Mid;
	Mid.ActorID = TEXT("Mid_1");
	Mid.ClassPath = TEXT("/Script/UWObjects.UWPlatform");
	Mid.Location = FVector(15000.0, 0.0, 0.0); // 150m
	Doc.Actors.Add(Mid);

	// Simulate what WorldToDocument does: compute SpawnPriority and sort
	FVector SpawnLocation = FVector::ZeroVector;
	for (const FUWActorRecord& Record : Doc.Actors)
	{
		if (Record.ClassPath.Contains(TEXT("PlayerStart")))
		{
			SpawnLocation = Record.Location;
			break;
		}
	}
	for (FUWActorRecord& Record : Doc.Actors)
	{
		Record.SpawnPriority = FVector::Dist(Record.Location, SpawnLocation);
	}
	Doc.Actors.Sort([](const FUWActorRecord& A, const FUWActorRecord& B) {
		return A.SpawnPriority < B.SpawnPriority;
	});

	// Verify order: PlayerStart(0) -> Near(500) -> Mid(15000) -> Far(50000)
	TestEqual(TEXT("First is PlayerStart"), Doc.Actors[0].ActorID, FString(TEXT("PlayerStart_0")));
	TestEqual(TEXT("Second is Near"), Doc.Actors[1].ActorID, FString(TEXT("Near_1")));
	TestEqual(TEXT("Third is Mid"), Doc.Actors[2].ActorID, FString(TEXT("Mid_1")));
	TestEqual(TEXT("Fourth is Far"), Doc.Actors[3].ActorID, FString(TEXT("Far_1")));

	// Verify band assignments
	TestEqual(TEXT("PlayerStart in Band 0"), UUWProgressiveLoader::GetBandForPriority(Doc.Actors[0].SpawnPriority), 0);
	TestEqual(TEXT("Near in Band 0"), UUWProgressiveLoader::GetBandForPriority(Doc.Actors[1].SpawnPriority), 0);
	TestEqual(TEXT("Mid in Band 2"), UUWProgressiveLoader::GetBandForPriority(Doc.Actors[2].SpawnPriority), 2);
	TestEqual(TEXT("Far in Band 3"), UUWProgressiveLoader::GetBandForPriority(Doc.Actors[3].SpawnPriority), 3);

	return true;
}

// ============================================================================
// No Spawn Point — Graceful Fallback
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProgressiveNoSpawnPoint,
	"UEWorlds.Creator.ProgressiveLoad.NoSpawnPointFallback",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProgressiveNoSpawnPoint::RunTest(const FString& Parameters)
{
	// Document with no PlayerStart — all actors should keep SpawnPriority 0
	FUWWorldDocument Doc;

	for (int32 i = 0; i < 5; ++i)
	{
		FUWActorRecord Actor;
		Actor.ActorID = FString::Printf(TEXT("Actor_%d"), i);
		Actor.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
		Actor.Location = FVector(i * 10000.0, 0.0, 0.0);
		Doc.Actors.Add(Actor);
	}

	// Try to find spawn — should fail
	bool bFoundSpawn = false;
	for (const FUWActorRecord& Record : Doc.Actors)
	{
		if (Record.ClassPath.Contains(TEXT("PlayerStart")))
		{
			bFoundSpawn = true;
			break;
		}
	}

	TestFalse(TEXT("No spawn found"), bFoundSpawn);

	// Without spawn point, priorities stay 0 — all Band 0
	for (const FUWActorRecord& Record : Doc.Actors)
	{
		TestEqual(TEXT("Priority stays 0"), Record.SpawnPriority, 0.0f);
		TestEqual(TEXT("Band 0 for priority 0"), UUWProgressiveLoader::GetBandForPriority(Record.SpawnPriority), 0);
	}

	return true;
}

// ============================================================================
// Progressive Loader Progress Tracking
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProgressiveLoaderProgress,
	"UEWorlds.Creator.ProgressiveLoad.ProgressTracking",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProgressiveLoaderProgress::RunTest(const FString& Parameters)
{
	// Verify progress and remaining count on a fresh loader (before BeginLoad)
	UUWProgressiveLoader* Loader = NewObject<UUWProgressiveLoader>();
	TestEqual(TEXT("Initial remaining is 0"), Loader->GetRemainingCount(), 0);
	TestEqual(TEXT("Initial progress is 1.0"), Loader->GetProgress(), 1.0f);
	TestFalse(TEXT("Not loading initially"), Loader->IsLoading());

	return true;
}

// ============================================================================
// SpawnPriority Preserved Through JSON Round-Trip With Multiple Actors
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProgressiveMultiActorRoundTrip,
	"UEWorlds.Creator.ProgressiveLoad.MultiActorPriorityRoundTrip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FProgressiveMultiActorRoundTrip::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;

	const float Priorities[] = { 0.f, 1500.f, 5000.f, 15000.f, 50000.f };
	for (int32 i = 0; i < 5; ++i)
	{
		FUWActorRecord Actor;
		Actor.ActorID = FString::Printf(TEXT("Actor_%d"), i);
		Actor.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
		Actor.SpawnPriority = Priorities[i];
		Doc.Actors.Add(Actor);
	}

	FString Json = UUWWorldSerializer::DocumentToJson(Doc);
	FUWWorldDocument Parsed;
	bool bOk = UUWWorldSerializer::JsonToDocument(Json, Parsed);
	TestTrue(TEXT("Parsed"), bOk);
	TestEqual(TEXT("Actor count"), Parsed.Actors.Num(), 5);

	for (int32 i = 0; i < 5; ++i)
	{
		TestEqual(
			*FString::Printf(TEXT("Actor_%d SpawnPriority"), i),
			Parsed.Actors[i].SpawnPriority,
			Priorities[i]);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
