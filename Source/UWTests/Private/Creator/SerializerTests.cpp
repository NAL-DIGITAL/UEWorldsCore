// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

// --- JSON round-trip ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerJsonRoundTrip,
	"UEWorlds.Creator.Serializer.JsonRoundTrip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerJsonRoundTrip::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	Doc.Metadata.WorldName = TEXT("TestWorld");
	Doc.Metadata.Author = TEXT("TestAuthor");
	Doc.Metadata.FormatVersion = 1;

	FUWActorRecord Actor;
	Actor.ActorID = TEXT("Switch_1");
	Actor.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
	Actor.Location = FVector(100.0, 200.0, 300.0);
	Actor.Rotation = FRotator(0.0, 90.0, 0.0);
	Actor.Scale = FVector(1.0, 1.0, 1.0);
	Doc.Actors.Add(Actor);

	// Serialize to JSON
	FString JsonString = UUWWorldSerializer::DocumentToJson(Doc);
	TestFalse(TEXT("JSON string is not empty"), JsonString.IsEmpty());

	// Parse back
	FUWWorldDocument ParsedDoc;
	bool bSuccess = UUWWorldSerializer::JsonToDocument(JsonString, ParsedDoc);
	TestTrue(TEXT("JSON parsed successfully"), bSuccess);

	// Verify metadata
	TestEqual(TEXT("WorldName preserved"), ParsedDoc.Metadata.WorldName, Doc.Metadata.WorldName);
	TestEqual(TEXT("Author preserved"), ParsedDoc.Metadata.Author, Doc.Metadata.Author);
	TestEqual(TEXT("FormatVersion preserved"), ParsedDoc.Metadata.FormatVersion, Doc.Metadata.FormatVersion);

	// Verify actors
	TestEqual(TEXT("Actor count preserved"), ParsedDoc.Actors.Num(), 1);
	if (ParsedDoc.Actors.Num() > 0)
	{
		TestEqual(TEXT("ActorID preserved"), ParsedDoc.Actors[0].ActorID, Actor.ActorID);
		TestEqual(TEXT("ClassPath preserved"), ParsedDoc.Actors[0].ClassPath, Actor.ClassPath);
		TestTrue(TEXT("Location preserved"), ParsedDoc.Actors[0].Location.Equals(Actor.Location, 0.01f));
	}

	return true;
}

// --- Empty document ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerEmptyDoc,
	"UEWorlds.Creator.Serializer.EmptyDocument",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerEmptyDoc::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	FString Json = UUWWorldSerializer::DocumentToJson(Doc);
	TestFalse(TEXT("Empty doc produces non-empty JSON"), Json.IsEmpty());

	FUWWorldDocument Parsed;
	bool bOk = UUWWorldSerializer::JsonToDocument(Json, Parsed);
	TestTrue(TEXT("Empty doc round-trips"), bOk);
	TestEqual(TEXT("Zero actors"), Parsed.Actors.Num(), 0);

	return true;
}

// --- Invalid JSON ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerInvalidJson,
	"UEWorlds.Creator.Serializer.InvalidJsonReturnsFailure",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerInvalidJson::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	bool bOk = UUWWorldSerializer::JsonToDocument(TEXT("{invalid json!!!}"), Doc);
	TestFalse(TEXT("Invalid JSON returns false"), bOk);
	return true;
}

// --- Multiple actors ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerMultipleActors,
	"UEWorlds.Creator.Serializer.MultipleActors",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerMultipleActors::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	Doc.Metadata.WorldName = TEXT("MultiActorWorld");

	for (int32 i = 0; i < 10; ++i)
	{
		FUWActorRecord Actor;
		Actor.ActorID = FString::Printf(TEXT("Actor_%d"), i);
		Actor.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
		Actor.Location = FVector(i * 100.0, 0.0, 0.0);
		Doc.Actors.Add(Actor);
	}

	FString Json = UUWWorldSerializer::DocumentToJson(Doc);
	FUWWorldDocument Parsed;
	bool bOk = UUWWorldSerializer::JsonToDocument(Json, Parsed);

	TestTrue(TEXT("Parsed successfully"), bOk);
	TestEqual(TEXT("All 10 actors preserved"), Parsed.Actors.Num(), 10);

	for (int32 i = 0; i < 10; ++i)
	{
		TestEqual(TEXT("Actor ID matches"), Parsed.Actors[i].ActorID,
			FString::Printf(TEXT("Actor_%d"), i));
	}

	return true;
}

// --- Connections round-trip ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerConnections,
	"UEWorlds.Creator.Serializer.ConnectionsPreserved",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerConnections::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	Doc.Metadata.WorldName = TEXT("ConnectionTest");

	FUWActorRecord Switch;
	Switch.ActorID = TEXT("Switch_1");
	Switch.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
	Doc.Actors.Add(Switch);

	FUWActorRecord Door;
	Door.ActorID = TEXT("Door_1");
	Door.ClassPath = TEXT("/Script/UWObjects.UWDoor");
	Doc.Actors.Add(Door);

	FUWConnectionRecord Conn;
	Conn.SourceActorID = TEXT("Switch_1");
	Conn.TargetActorID = TEXT("Door_1");
	Conn.SignalName = TEXT("Activated");
	Doc.Connections.Add(Conn);

	FString Json = UUWWorldSerializer::DocumentToJson(Doc);
	FUWWorldDocument Parsed;
	bool bOk = UUWWorldSerializer::JsonToDocument(Json, Parsed);

	TestTrue(TEXT("Parsed"), bOk);
	TestEqual(TEXT("Connection count"), Parsed.Connections.Num(), 1);
	if (Parsed.Connections.Num() > 0)
	{
		TestEqual(TEXT("Source ID"), Parsed.Connections[0].SourceActorID, FString(TEXT("Switch_1")));
		TestEqual(TEXT("Target ID"), Parsed.Connections[0].TargetActorID, FString(TEXT("Door_1")));
		TestEqual(TEXT("Signal name"), Parsed.Connections[0].SignalName, FString(TEXT("Activated")));
	}

	return true;
}

// --- Properties round-trip ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerProperties,
	"UEWorlds.Creator.Serializer.PropertiesRoundTrip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerProperties::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	FUWActorRecord Actor;
	Actor.ActorID = TEXT("Switch_Prop");
	Actor.ClassPath = TEXT("/Script/UWObjects.UWSwitch");

	Actor.Properties.Add(TEXT("SwitchType"), FUWPropertyValue::FromString(TEXT("Toggle")));
	Actor.Properties.Add(TEXT("Cooldown"), FUWPropertyValue::FromFloat(0.5f));

	Doc.Actors.Add(Actor);

	FString Json = UUWWorldSerializer::DocumentToJson(Doc);
	FUWWorldDocument Parsed;
	bool bOk = UUWWorldSerializer::JsonToDocument(Json, Parsed);

	TestTrue(TEXT("Parsed"), bOk);
	if (Parsed.Actors.Num() > 0)
	{
		TestTrue(TEXT("SwitchType property exists"), Parsed.Actors[0].Properties.Contains(TEXT("SwitchType")));
		TestEqual(TEXT("SwitchType value"), Parsed.Actors[0].Properties[TEXT("SwitchType")].GetString(), TEXT("Toggle"));
		TestTrue(TEXT("Cooldown property exists"), Parsed.Actors[0].Properties.Contains(TEXT("Cooldown")));
		TestEqual(TEXT("Cooldown type"), Parsed.Actors[0].Properties[TEXT("Cooldown")].Type, FString(TEXT("float")));
	}

	return true;
}

// --- File save/load ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerFileSaveLoad,
	"UEWorlds.Creator.Serializer.FileSaveAndLoad",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerFileSaveLoad::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	Doc.Metadata.WorldName = TEXT("FileTestWorld");

	FUWActorRecord Actor;
	Actor.ActorID = TEXT("FileActor_1");
	Actor.ClassPath = TEXT("/Script/UWObjects.UWPlatform");
	Actor.Location = FVector(500.0, 600.0, 700.0);
	Doc.Actors.Add(Actor);

	FString TempPath = FPaths::ProjectSavedDir() / TEXT("Tests") / TEXT("TestWorld.json");

	bool bSaved = UUWWorldSerializer::SaveDocumentToFile(Doc, TempPath);
	TestTrue(TEXT("File saved"), bSaved);

	FUWWorldDocument Loaded;
	bool bLoaded = UUWWorldSerializer::LoadDocumentFromFile(TempPath, Loaded);
	TestTrue(TEXT("File loaded"), bLoaded);
	TestEqual(TEXT("WorldName preserved"), Loaded.Metadata.WorldName, FString(TEXT("FileTestWorld")));
	TestEqual(TEXT("Actor count"), Loaded.Actors.Num(), 1);

	// Cleanup
	IFileManager::Get().Delete(*TempPath);

	return true;
}

// --- Nonexistent file ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerMissingFile,
	"UEWorlds.Creator.Serializer.MissingFileReturnsFailure",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerMissingFile::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	bool bLoaded = UUWWorldSerializer::LoadDocumentFromFile(TEXT("/nonexistent/path/file.json"), Doc);
	TestFalse(TEXT("Missing file returns false"), bLoaded);
	return true;
}

// --- Document::FindActor ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerFindActor,
	"UEWorlds.Creator.Serializer.FindActorById",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerFindActor::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	FUWActorRecord A1;
	A1.ActorID = TEXT("Alpha");
	A1.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
	Doc.Actors.Add(A1);

	FUWActorRecord A2;
	A2.ActorID = TEXT("Beta");
	A2.ClassPath = TEXT("/Script/UWObjects.UWDoor");
	Doc.Actors.Add(A2);

	const FUWActorRecord* Found = Doc.FindActor(TEXT("Beta"));
	TestNotNull(TEXT("Found Beta"), Found);
	if (Found)
	{
		TestEqual(TEXT("Correct class"), Found->ClassPath, FString(TEXT("/Script/UWObjects.UWDoor")));
	}

	const FUWActorRecord* NotFound = Doc.FindActor(TEXT("Gamma"));
	TestNull(TEXT("Gamma not found"), NotFound);

	return true;
}

// --- GenerateActorID uniqueness ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerGenerateID,
	"UEWorlds.Creator.Serializer.GenerateUniqueActorID",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerGenerateID::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;

	FString ID1 = Doc.GenerateActorID(TEXT("Switch"));
	FUWActorRecord A1;
	A1.ActorID = ID1;
	Doc.Actors.Add(A1);

	FString ID2 = Doc.GenerateActorID(TEXT("Switch"));
	TestNotEqual(TEXT("Generated IDs are unique"), ID1, ID2);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
