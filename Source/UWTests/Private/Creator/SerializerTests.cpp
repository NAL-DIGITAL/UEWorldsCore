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
	AddExpectedError(TEXT("failed to parse JSON to document"), EAutomationExpectedErrorFlags::Contains, 0);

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
	AddExpectedError(TEXT("failed to read"), EAutomationExpectedErrorFlags::Contains, 0);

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

// --- Binary buffer round-trip ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerBinaryRoundTrip,
	"UEWorlds.Creator.Serializer.BinaryBufferRoundTrip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerBinaryRoundTrip::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	Doc.Metadata.WorldName = TEXT("BinaryTestWorld");
	Doc.Metadata.Author = TEXT("TestAuthor");

	for (int32 i = 0; i < 50; ++i)
	{
		FUWActorRecord Actor;
		Actor.ActorID = FString::Printf(TEXT("Actor_%d"), i);
		Actor.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
		Actor.Location = FVector(i * 100.0, i * 50.0, 0.0);
		Actor.Properties.Add(TEXT("SwitchType"), FUWPropertyValue::FromString(TEXT("Toggle")));
		Actor.Properties.Add(TEXT("Cooldown"), FUWPropertyValue::FromFloat(0.5f));
		Doc.Actors.Add(Actor);
	}

	// Serialize to binary buffer
	TArray<uint8> Buffer;
	bool bSerialized = UUWWorldSerializer::DocumentToBuffer(Doc, Buffer);
	TestTrue(TEXT("Serialized to buffer"), bSerialized);
	TestTrue(TEXT("Buffer not empty"), Buffer.Num() > 0);

	// Verify UWLD header
	TestEqual(TEXT("Magic byte 0"), Buffer[0], (uint8)'U');
	TestEqual(TEXT("Magic byte 1"), Buffer[1], (uint8)'W');
	TestEqual(TEXT("Magic byte 2"), Buffer[2], (uint8)'L');
	TestEqual(TEXT("Magic byte 3"), Buffer[3], (uint8)'D');
	TestEqual(TEXT("Version byte"), Buffer[4], (uint8)2);

	// Deserialize from buffer
	FUWWorldDocument Parsed;
	bool bDeserialized = UUWWorldSerializer::BufferToDocument(Buffer, Parsed);
	TestTrue(TEXT("Deserialized from buffer"), bDeserialized);

	TestEqual(TEXT("WorldName preserved"), Parsed.Metadata.WorldName, FString(TEXT("BinaryTestWorld")));
	TestEqual(TEXT("Author preserved"), Parsed.Metadata.Author, FString(TEXT("TestAuthor")));
	TestEqual(TEXT("All 50 actors preserved"), Parsed.Actors.Num(), 50);

	return true;
}

// --- Binary compression ratio ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerCompressionRatio,
	"UEWorlds.Creator.Serializer.CompressionSavesSpace",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerCompressionRatio::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	Doc.Metadata.WorldName = TEXT("LargeWorld");

	// Build a document with many similar actors (high compression ratio expected)
	for (int32 i = 0; i < 200; ++i)
	{
		FUWActorRecord Actor;
		Actor.ActorID = FString::Printf(TEXT("Platform_%d"), i);
		Actor.ClassPath = TEXT("/Script/UWObjects.UWPlatform");
		Actor.Location = FVector(i * 200.0, 0.0, 0.0);
		Actor.Properties.Add(TEXT("MoveSpeed"), FUWPropertyValue::FromFloat(200.0f));
		Actor.Properties.Add(TEXT("MovementMode"), FUWPropertyValue::FromString(TEXT("PingPong")));
		Doc.Actors.Add(Actor);
	}

	// Get raw JSON size
	FString JsonString = UUWWorldSerializer::DocumentToJson(Doc);
	FTCHARToUTF8 Utf8Json(*JsonString);
	const int32 RawJsonSize = Utf8Json.Length();

	// Get binary buffer size
	TArray<uint8> Buffer;
	bool bOk = UUWWorldSerializer::DocumentToBuffer(Doc, Buffer);
	TestTrue(TEXT("Serialized"), bOk);

	// Binary should be smaller than raw JSON (Oodle compresses well on repetitive data)
	UE_LOG(LogTemp, Log, TEXT("Compression: raw JSON = %d bytes, binary = %d bytes (%.1f%% ratio)"),
		RawJsonSize, Buffer.Num(), 100.0f * Buffer.Num() / RawJsonSize);
	TestTrue(TEXT("Binary smaller than raw JSON"), Buffer.Num() < RawJsonSize);

	return true;
}

// --- Legacy JSON file auto-detection ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerLegacyJsonLoad,
	"UEWorlds.Creator.Serializer.LegacyJsonFileAutoDetected",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerLegacyJsonLoad::RunTest(const FString& Parameters)
{
	// Create a document and save as raw JSON (simulating legacy format)
	FUWWorldDocument Doc;
	Doc.Metadata.WorldName = TEXT("LegacyWorld");
	FUWActorRecord Actor;
	Actor.ActorID = TEXT("Legacy_1");
	Actor.ClassPath = TEXT("/Script/UWObjects.UWDoor");
	Doc.Actors.Add(Actor);

	FString JsonString = UUWWorldSerializer::DocumentToJson(Doc);
	FString TempPath = FPaths::ProjectSavedDir() / TEXT("Tests") / TEXT("LegacyWorld.json");
	FFileHelper::SaveStringToFile(JsonString, *TempPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

	// Load using the new auto-detecting LoadDocumentFromFile
	FUWWorldDocument Loaded;
	bool bLoaded = UUWWorldSerializer::LoadDocumentFromFile(TempPath, Loaded);
	TestTrue(TEXT("Legacy JSON loaded"), bLoaded);
	TestEqual(TEXT("WorldName preserved"), Loaded.Metadata.WorldName, FString(TEXT("LegacyWorld")));
	TestEqual(TEXT("Actor count"), Loaded.Actors.Num(), 1);
	TestEqual(TEXT("ActorID"), Loaded.Actors[0].ActorID, FString(TEXT("Legacy_1")));

	IFileManager::Get().Delete(*TempPath);
	return true;
}

// --- Binary file save/load round-trip ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSerializerBinaryFileSaveLoad,
	"UEWorlds.Creator.Serializer.BinaryFileSaveAndLoad",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSerializerBinaryFileSaveLoad::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;
	Doc.Metadata.WorldName = TEXT("BinaryFileWorld");

	FUWActorRecord Actor;
	Actor.ActorID = TEXT("BinActor_1");
	Actor.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
	Actor.Location = FVector(100.0, 200.0, 300.0);
	Doc.Actors.Add(Actor);

	FString TempPath = FPaths::ProjectSavedDir() / TEXT("Tests") / TEXT("TestWorld.uwld");

	bool bSaved = UUWWorldSerializer::SaveDocumentToFile(Doc, TempPath);
	TestTrue(TEXT("Binary file saved"), bSaved);

	FUWWorldDocument Loaded;
	bool bLoaded = UUWWorldSerializer::LoadDocumentFromFile(TempPath, Loaded);
	TestTrue(TEXT("Binary file loaded"), bLoaded);
	TestEqual(TEXT("WorldName preserved"), Loaded.Metadata.WorldName, FString(TEXT("BinaryFileWorld")));
	TestEqual(TEXT("Actor count"), Loaded.Actors.Num(), 1);
	if (Loaded.Actors.Num() > 0)
	{
		TestTrue(TEXT("Location preserved"), Loaded.Actors[0].Location.Equals(FVector(100.0, 200.0, 300.0), 0.01f));
	}

	IFileManager::Get().Delete(*TempPath);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
