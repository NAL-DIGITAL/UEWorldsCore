// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#include "Creator/UWDocumentComposer.h"
#include "Creator/UWWorldFormat.h"
#include "Creator/UWWorldText.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * A world as text on disk, and one document placed inside another.
 *
 * Two properties carry the whole idea and neither is obvious from reading the code: the text has to
 * be **the same bytes every time** or every save is a diff, and a nested document has to keep its
 * own names while gaining a prefix, or two copies of the same room collide the moment there are
 * two of them.
 */

namespace
{
	FUWActorRecord MakeActor(const FString& ID, const FString& ClassPath,
		const FVector& Location = FVector::ZeroVector)
	{
		FUWActorRecord Record;
		Record.ActorID = ID;
		Record.ClassPath = ClassPath;
		Record.Location = Location;
		return Record;
	}

	FUWActorRecord MakePlacement(const FString& ID, const FString& DocumentRef,
		const FVector& Location = FVector::ZeroVector,
		const FRotator& Rotation = FRotator::ZeroRotator)
	{
		FUWActorRecord Record;
		Record.ActorID = ID;
		Record.DocumentRef = DocumentRef;
		Record.Location = Location;
		Record.Rotation = Rotation;
		return Record;
	}

	/** A room: a door attached to a frame, and a switch wired to the door. */
	FUWWorldDocument MakeRoom()
	{
		FUWWorldDocument Room;
		Room.Metadata.WorldName = TEXT("Room");
		Room.Actors.Add(MakeActor(TEXT("frame"), TEXT("/Script/UWObjects.UWDoorFrame"),
			FVector(100.f, 0.f, 0.f)));

		FUWActorRecord Door = MakeActor(TEXT("door"), TEXT("/Script/UWObjects.UWDoor"),
			FVector(0.f, 0.f, 50.f));
		Door.ParentActorID = TEXT("frame");
		Door.Properties.Add(TEXT("bLocked"), FUWPropertyValue::FromBool(false));
		Room.Actors.Add(Door);

		Room.Actors.Add(MakeActor(TEXT("switch"), TEXT("/Script/UWObjects.UWSwitch"),
			FVector(200.f, 0.f, 0.f)));

		FUWConnectionRecord Wire;
		Wire.SourceActorID = TEXT("switch");
		Wire.TargetActorID = TEXT("door");
		Wire.SignalName = TEXT("Toggle");
		Room.Connections.Add(Wire);
		return Room;
	}

	const FUWActorRecord* Find(const FUWWorldDocument& Document, const FString& ID)
	{
		for (const FUWActorRecord& Record : Document.Actors)
		{
			if (Record.ActorID == ID)
			{
				return &Record;
			}
		}
		return nullptr;
	}
}

// ─── The text ────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWWorldTextIsCanonical,
	"UEWorlds.Creator.WorldText.TheSameDocumentAlwaysWritesTheSameBytes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWWorldTextIsCanonical::RunTest(const FString& Parameters)
{
	FUWWorldDocument Room = MakeRoom();

	const FString First = UWWorldText::ToText(Room);
	TestFalse(TEXT("Something was written"), First.IsEmpty());

	// Written twice from the same document, and once more through a round trip. A format whose
	// output depends on hash order or insertion order makes every save a diff of the whole file.
	TestEqual(TEXT("Writing it twice gives the same bytes"), UWWorldText::ToText(Room), First);

	FUWWorldDocument Reloaded;
	TestTrue(TEXT("It reads back"), UWWorldText::FromText(First, Reloaded));
	TestEqual(TEXT("And writes out identically after a round trip"),
		UWWorldText::ToText(Reloaded), First);

	// LF, and one at the end: a file that ends without a newline shows up in every diff as a
	// changed last line, and CRLF makes the same document differ between machines.
	TestFalse(TEXT("No carriage returns"), First.Contains(TEXT("\r")));
	TestTrue(TEXT("It ends with a newline"), First.EndsWith(TEXT("\n")));

	// Keys in order. "Actors" comes before "Connections" comes before "Metadata" whatever order
	// the struct declares them in.
	const int32 ActorsAt = First.Find(TEXT("\"Actors\""));
	const int32 ConnectionsAt = First.Find(TEXT("\"Connections\""));
	const int32 MetadataAt = First.Find(TEXT("\"Metadata\""));
	TestTrue(TEXT("Top-level keys are sorted"),
		ActorsAt >= 0 && ActorsAt < ConnectionsAt && ConnectionsAt < MetadataAt);

	// Nothing that says nothing. A record has thirty-odd fields and uses five; the file must show
	// the five. Everything dropped parses back to what the struct defaults to anyway.
	TestFalse(TEXT("Empty strings are not written"), First.Contains(TEXT("\"\"")));
	TestFalse(TEXT("Empty lists are not written"), First.Contains(TEXT("[]")));
	TestFalse(TEXT("A record with no template does not mention templates"),
		First.Contains(TEXT("TemplateID")));

	// But a false is a value, not an absence.
	TestTrue(TEXT("A property set to false survives"), First.Contains(TEXT("bLocked")));
	TestTrue(TEXT("What matters is readable"), First.Contains(TEXT("UWSwitch")));

	// And the round trip really kept it all.
	const FUWActorRecord* Door = Find(Reloaded, TEXT("door"));
	TestNotNull(TEXT("The door came back"), Door);
	if (Door)
	{
		TestEqual(TEXT("Attached to its frame"), Door->ParentActorID, FString(TEXT("frame")));
		TestEqual(TEXT("Where it was"), Door->Location, FVector(0.f, 0.f, 50.f));
		TestTrue(TEXT("With its property"), Door->Properties.Contains(TEXT("bLocked")));
	}
	TestEqual(TEXT("And the wire between the switch and the door"), Reloaded.Connections.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWWorldTextKeepsTemplates,
	"UEWorlds.Creator.WorldText.LoadingDoesNotRewriteWhatTheAuthorWrote",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWWorldTextKeepsTemplates::RunTest(const FString& Parameters)
{
	FUWWorldDocument Document;

	FUWActorRecord Template = MakeActor(TEXT("crate_base"), TEXT("/Script/UWObjects.UWPickup"));
	Template.bIsTemplate = true;
	Template.Properties.Add(TEXT("Mass"), FUWPropertyValue::FromFloat(10.f));
	Document.Actors.Add(Template);

	FUWActorRecord Instance = MakeActor(TEXT("crate_1"), FString());
	Instance.TemplateID = TEXT("crate_base");
	Document.Actors.Add(Instance);

	FUWWorldDocument Reloaded;
	TestTrue(TEXT("It reads back"), UWWorldText::FromText(UWWorldText::ToText(Document), Reloaded));

	// The point: a file is the author's document, not the resolved result. Expanding templates on
	// load would write the expansion back out on the next save and lose the template for good.
	const FUWActorRecord* Crate = Find(Reloaded, TEXT("crate_1"));
	TestNotNull(TEXT("The instance is still there"), Crate);
	if (Crate)
	{
		TestEqual(TEXT("Still pointing at its template"), Crate->TemplateID, FString(TEXT("crate_base")));
		TestFalse(TEXT("And has not swallowed the template's properties"),
			Crate->Properties.Contains(TEXT("Mass")));
	}
	TestNotNull(TEXT("The template itself survived"), Find(Reloaded, TEXT("crate_base")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWWorldTextOnDisk,
	"UEWorlds.Creator.WorldText.ItGoesToDiskAndComesBackAndCanBeFound",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWWorldTextOnDisk::RunTest(const FString& Parameters)
{
	const FString Folder = FPaths::ConvertRelativePathToFull(
		FPaths::ProjectIntermediateDir() / TEXT("UWWorldTextTests"));
	IFileManager::Get().DeleteDirectory(*Folder, false, true);

	const FUWWorldDocument Room = MakeRoom();
	const FString Path = UWWorldText::PathFor(TEXT("room"), Folder);

	TestTrue(TEXT("The name becomes a path"), Path.EndsWith(TEXT("room.uworld.json")));
	TestEqual(TEXT("And the path becomes the name back"), UWWorldText::NameFor(Path),
		FString(TEXT("room")));
	TestEqual(TEXT("A name that already has the extension is not given it twice"),
		UWWorldText::PathFor(TEXT("room.uworld.json"), Folder), Path);

	TestTrue(TEXT("It saves"), UWWorldText::SaveToFile(Room, Path));

	FUWWorldDocument Loaded;
	TestTrue(TEXT("It loads"), UWWorldText::LoadFromFile(Path, Loaded));
	TestEqual(TEXT("With everything in it"), Loaded.Actors.Num(), Room.Actors.Num());
	TestEqual(TEXT("Byte for byte"), UWWorldText::ToText(Loaded), UWWorldText::ToText(Room));

	// No BOM: it is invisible in an editor and breaks anything that reads the first byte — the
	// same trap the uproject sits in.
	TArray<uint8> Bytes;
	if (FFileHelper::LoadFileToArray(Bytes, *Path) && Bytes.Num() >= 3)
	{
		TestFalse(TEXT("No byte order mark"),
			Bytes[0] == 0xEF && Bytes[1] == 0xBB && Bytes[2] == 0xBF);
	}

	UWWorldText::SaveToFile(Room, UWWorldText::PathFor(TEXT("aaa"), Folder));
	UWWorldText::SaveToFile(Room, UWWorldText::PathFor(TEXT("zzz"), Folder));

	const TArray<FString> Found = UWWorldText::FindDocuments(Folder);
	TestEqual(TEXT("All three are found"), Found.Num(), 3);
	if (Found.Num() == 3)
	{
		// Sorted, because the order a file system hands files back in is nobody's contract, and a
		// build that depends on it is a build that differs between machines.
		TestEqual(TEXT("In a fixed order"), UWWorldText::NameFor(Found[0]), FString(TEXT("aaa")));
		TestEqual(TEXT("In a fixed order"), UWWorldText::NameFor(Found[2]), FString(TEXT("zzz")));
	}

	FUWWorldDocument Missing;
	TestFalse(TEXT("A document that is not there fails rather than pretends"),
		UWWorldText::LoadFromFile(UWWorldText::PathFor(TEXT("nope"), Folder), Missing));

	IFileManager::Get().DeleteDirectory(*Folder, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWWorldTextStableIDs,
	"UEWorlds.Creator.WorldText.MissingIDsAreFilledInTheSameWayEveryTime",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWWorldTextStableIDs::RunTest(const FString& Parameters)
{
	FUWWorldDocument Document;
	Document.Actors.Add(MakeActor(FString(), TEXT("/Script/UWObjects.UWSwitch")));
	Document.Actors.Add(MakeActor(FString(), TEXT("/Script/UWObjects.UWSwitch")));
	Document.Actors.Add(MakeActor(TEXT("keep_me"), TEXT("/Script/UWObjects.UWDoor")));
	Document.Actors.Add(MakePlacement(FString(), TEXT("room")));

	FUWWorldDocument Twin = Document;

	TArray<FString> Problems;
	TestTrue(TEXT("Something was filled in"), UWWorldText::EnsureStableIDs(Document, Problems));
	TestEqual(TEXT("Nothing was wrong with it"), Problems.Num(), 0);

	TestEqual(TEXT("Named after its class"), Document.Actors[0].ActorID, FString(TEXT("UWSwitch_001")));
	TestEqual(TEXT("And numbered on from there"), Document.Actors[1].ActorID, FString(TEXT("UWSwitch_002")));
	TestEqual(TEXT("An ID the author gave is left alone"), Document.Actors[2].ActorID,
		FString(TEXT("keep_me")));
	TestEqual(TEXT("A placed document is named after the document"), Document.Actors[3].ActorID,
		FString(TEXT("room_001")));

	// The whole reason not to use a GUID: run it again on the same input and get the same names,
	// or a reference from another document means nothing and every save rewrites the file.
	TArray<FString> Ignored;
	UWWorldText::EnsureStableIDs(Twin, Ignored);
	for (int32 Index = 0; Index < Document.Actors.Num(); ++Index)
	{
		TestEqual(TEXT("The same input gives the same names"),
			Twin.Actors[Index].ActorID, Document.Actors[Index].ActorID);
	}

	TestFalse(TEXT("Running it again changes nothing"),
		UWWorldText::EnsureStableIDs(Document, Ignored));

	// Two actors sharing a name is reported, because a reference to that name is ambiguous.
	FUWWorldDocument Clashing;
	Clashing.Actors.Add(MakeActor(TEXT("door"), TEXT("/Script/UWObjects.UWDoor")));
	Clashing.Actors.Add(MakeActor(TEXT("door"), TEXT("/Script/UWObjects.UWDoor")));
	TArray<FString> Clashes;
	UWWorldText::EnsureStableIDs(Clashing, Clashes);
	TestEqual(TEXT("A duplicate name is reported"), Clashes.Num(), 1);
	return true;
}

// ─── The nesting ─────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWComposeNesting,
	"UEWorlds.Creator.Compose.ADocumentInsideADocumentKeepsItsOwnNames",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWComposeNesting::RunTest(const FString& Parameters)
{
	TMap<FString, FUWWorldDocument> Library;
	Library.Add(TEXT("room"), MakeRoom());

	FUWWorldDocument Level;
	Level.Actors.Add(MakeActor(TEXT("ground"), TEXT("/Script/Engine.StaticMeshActor")));
	Level.Actors.Add(MakePlacement(TEXT("north"), TEXT("room"), FVector(1000.f, 0.f, 0.f)));
	Level.Actors.Add(MakePlacement(TEXT("south"), TEXT("room"), FVector(0.f, 2000.f, 0.f),
		FRotator(0.f, 90.f, 0.f)));

	TestEqual(TEXT("It knows what it places"),
		FUWDocumentComposer::DirectReferences(Level).Num(), 1);

	TArray<FString> Problems;
	TestTrue(TEXT("It composes"),
		FUWDocumentComposer::Compose(Level, FUWDocumentComposer::MapLoader(Library), Problems));
	TestEqual(TEXT("With nothing wrong"), Problems.Num(), 0);

	// One real actor plus two rooms of three.
	TestEqual(TEXT("Everything is there once"), Level.Actors.Num(), 7);
	TestNotNull(TEXT("The level's own actor is untouched"), Find(Level, TEXT("ground")));

	// The prefix is the point: two copies of the same room, and nothing collides.
	TestNotNull(TEXT("The north door"), Find(Level, TEXT("north/door")));
	TestNotNull(TEXT("The south door"), Find(Level, TEXT("south/door")));
	TestNull(TEXT("And no bare 'door' left over"), Find(Level, TEXT("door")));

	const FUWActorRecord* NorthFrame = Find(Level, TEXT("north/frame"));
	TestNotNull(TEXT("The north frame"), NorthFrame);
	if (NorthFrame)
	{
		// A root moves with the thing that placed it: 100 inside the room, 1000 for the placement.
		TestEqual(TEXT("A root is placed where the instance stands"),
			NorthFrame->Location, FVector(1100.f, 0.f, 0.f));
		TestEqual(TEXT("And lands in a folder named after it"),
			NorthFrame->FolderPath, FString(TEXT("north")));
	}

	const FUWActorRecord* NorthDoor = Find(Level, TEXT("north/door"));
	if (NorthDoor)
	{
		// Attached to something, so its transform is already relative and must not move twice.
		TestEqual(TEXT("A child keeps the transform it had"), NorthDoor->Location,
			FVector(0.f, 0.f, 50.f));
		TestEqual(TEXT("And still points at its own parent"), NorthDoor->ParentActorID,
			FString(TEXT("north/frame")));
	}

	const FUWActorRecord* SouthFrame = Find(Level, TEXT("south/frame"));
	if (SouthFrame)
	{
		// Turned a quarter turn, so the frame that was 100 along X is now 100 along Y.
		TestTrue(TEXT("A rotated placement rotates what is inside it"),
			SouthFrame->Location.Equals(FVector(0.f, 2100.f, 0.f), 0.1f));
	}

	// Wires inside a room are wires inside that copy of the room, not between the two copies.
	TestEqual(TEXT("Both rooms brought their wiring"), Level.Connections.Num(), 2);
	bool bNorthWired = false;
	bool bSouthWired = false;
	for (const FUWConnectionRecord& Wire : Level.Connections)
	{
		bNorthWired |= Wire.SourceActorID == TEXT("north/switch") && Wire.TargetActorID == TEXT("north/door");
		bSouthWired |= Wire.SourceActorID == TEXT("south/switch") && Wire.TargetActorID == TEXT("south/door");
	}
	TestTrue(TEXT("The north switch works the north door"), bNorthWired);
	TestTrue(TEXT("And the south switch the south one"), bSouthWired);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWComposeOverrides,
	"UEWorlds.Creator.Compose.OneCopyCanDifferFromTheOther",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWComposeOverrides::RunTest(const FString& Parameters)
{
	TMap<FString, FUWWorldDocument> Library;
	Library.Add(TEXT("room"), MakeRoom());

	FUWWorldDocument Level;

	FUWActorRecord Locked = MakePlacement(TEXT("vault"), TEXT("room"));
	Locked.Overrides.Add(TEXT("door.bLocked"), FUWPropertyValue::FromBool(true));
	Locked.Overrides.Add(TEXT("switch.Location"), FUWPropertyValue::FromVector(FVector(9.f, 8.f, 7.f)));
	Locked.Overrides.Add(TEXT("nobody.Thing"), FUWPropertyValue::FromBool(true));
	Level.Actors.Add(Locked);

	Level.Actors.Add(MakePlacement(TEXT("hall"), TEXT("room")));

	TArray<FString> Problems;
	FUWDocumentComposer::Compose(Level, FUWDocumentComposer::MapLoader(Library), Problems);

	const FUWActorRecord* VaultDoor = Find(Level, TEXT("vault/door"));
	const FUWActorRecord* HallDoor = Find(Level, TEXT("hall/door"));
	TestNotNull(TEXT("The vault door"), VaultDoor);
	TestNotNull(TEXT("The hall door"), HallDoor);

	if (VaultDoor && HallDoor)
	{
		TestTrue(TEXT("The vault's door is locked"),
			VaultDoor->Properties[TEXT("bLocked")].GetBool());

		// The other copy is untouched. An override that leaked into the shared document would lock
		// every door in the level, which is the failure this arrangement exists to prevent.
		TestFalse(TEXT("The hall's door is not"),
			HallDoor->Properties[TEXT("bLocked")].GetBool());
	}

	const FUWActorRecord* VaultSwitch = Find(Level, TEXT("vault/switch"));
	if (VaultSwitch)
	{
		TestEqual(TEXT("Location is understood as the transform, not a property"),
			VaultSwitch->Location, FVector(9.f, 8.f, 7.f));
	}

	// An override aimed at nothing is reported rather than ignored: silently doing nothing is how
	// a document drifts away from what its author believes it says.
	TestEqual(TEXT("The override that hits nothing is reported"), Problems.Num(), 1);
	if (Problems.Num() == 1)
	{
		TestTrue(TEXT("And says which one"), Problems[0].Contains(TEXT("nobody")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWComposeRefusesLoops,
	"UEWorlds.Creator.Compose.ALoopIsRefusedRatherThanFollowed",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWComposeRefusesLoops::RunTest(const FString& Parameters)
{
	// A document that contains itself. Following it is an infinite level and a hung editor.
	{
		FUWWorldDocument Ouroboros;
		Ouroboros.Actors.Add(MakeActor(TEXT("floor"), TEXT("/Script/Engine.StaticMeshActor")));
		Ouroboros.Actors.Add(MakePlacement(TEXT("again"), TEXT("self")));

		TMap<FString, FUWWorldDocument> Library;
		Library.Add(TEXT("self"), Ouroboros);

		FUWWorldDocument Level;
		Level.Actors.Add(MakePlacement(TEXT("start"), TEXT("self")));

		TArray<FString> Problems;
		TestFalse(TEXT("It refuses"),
			FUWDocumentComposer::Compose(Level, FUWDocumentComposer::MapLoader(Library), Problems));
		TestTrue(TEXT("And says it was a loop"), Problems.Num() > 0);
		TestTrue(TEXT("Naming the document"), Problems[0].Contains(TEXT("self")));

		// The rest of the level still came through: one broken reference is one thing missing, not
		// a level that will not open.
		TestNotNull(TEXT("What could be placed still was"), Find(Level, TEXT("start/floor")));
	}

	// Two documents that place each other.
	{
		FUWWorldDocument A;
		A.Actors.Add(MakePlacement(TEXT("toB"), TEXT("b")));
		FUWWorldDocument B;
		B.Actors.Add(MakePlacement(TEXT("toA"), TEXT("a")));

		TMap<FString, FUWWorldDocument> Library;
		Library.Add(TEXT("a"), A);
		Library.Add(TEXT("b"), B);

		FUWWorldDocument Level;
		Level.Actors.Add(MakePlacement(TEXT("root"), TEXT("a")));

		TArray<FString> Problems;
		TestFalse(TEXT("A pair that place each other is refused too"),
			FUWDocumentComposer::Compose(Level, FUWDocumentComposer::MapLoader(Library), Problems));
	}

	// A reference to a document that is not there.
	{
		FUWWorldDocument Level;
		Level.Actors.Add(MakeActor(TEXT("ground"), TEXT("/Script/Engine.StaticMeshActor")));
		Level.Actors.Add(MakePlacement(TEXT("missing"), TEXT("no_such_room")));

		TArray<FString> Problems;
		const TMap<FString, FUWWorldDocument> Empty;
		TestFalse(TEXT("A missing document is a problem"),
			FUWDocumentComposer::Compose(Level, FUWDocumentComposer::MapLoader(Empty), Problems));
		TestEqual(TEXT("And the level still has what it did have"), Level.Actors.Num(), 1);
	}

	// A placement with no ID: nothing inside it could be named, so it cannot be placed.
	{
		FUWWorldDocument Level;
		Level.Actors.Add(MakePlacement(FString(), TEXT("room")));

		TMap<FString, FUWWorldDocument> Library;
		Library.Add(TEXT("room"), MakeRoom());

		TArray<FString> Problems;
		TestFalse(TEXT("A nameless placement is refused"),
			FUWDocumentComposer::Compose(Level, FUWDocumentComposer::MapLoader(Library), Problems));
		TestEqual(TEXT("And nothing was spliced in"), Level.Actors.Num(), 0);
	}

	// A document with nothing nested in it composes to itself, whatever the loader says.
	{
		FUWWorldDocument Plain = MakeRoom();
		TArray<FString> Problems;
		TestTrue(TEXT("A flat document needs no loader"),
			FUWDocumentComposer::Compose(Plain, FUWDocumentComposer::FLoader(), Problems));
		TestEqual(TEXT("And is unchanged"), Plain.Actors.Num(), 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWComposeDepth,
	"UEWorlds.Creator.Compose.NestingIsAllowedDeepButNotForever",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWComposeDepth::RunTest(const FString& Parameters)
{
	// A chain of distinct documents, each placing the next. No cycle, so only the depth cap stops
	// it — and it must stop, because a generator can produce a chain like this by accident.
	const int32 Length = FUWDocumentComposer::MaxDepth + 4;

	TMap<FString, FUWWorldDocument> Library;
	for (int32 Index = 0; Index < Length; ++Index)
	{
		FUWWorldDocument Link;
		Link.Actors.Add(MakeActor(FString::Printf(TEXT("floor_%d"), Index),
			TEXT("/Script/Engine.StaticMeshActor")));
		if (Index + 1 < Length)
		{
			Link.Actors.Add(MakePlacement(TEXT("next"),
				FString::Printf(TEXT("link_%d"), Index + 1)));
		}
		Library.Add(FString::Printf(TEXT("link_%d"), Index), Link);
	}

	FUWWorldDocument Level;
	Level.Actors.Add(MakePlacement(TEXT("chain"), TEXT("link_0")));

	TArray<FString> Problems;
	TestFalse(TEXT("Too deep is refused"),
		FUWDocumentComposer::Compose(Level, FUWDocumentComposer::MapLoader(Library), Problems));
	TestTrue(TEXT("And says how deep it went"), Problems.Num() > 0);

	// It stopped, and it stopped having done the work it could: one floor per level it managed.
	TestTrue(TEXT("It composed as far as it was allowed"), Level.Actors.Num() >= 8);
	TestTrue(TEXT("But not the whole chain"), Level.Actors.Num() <= Length);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWComposeFromDisk,
	"UEWorlds.Creator.Compose.ADocumentOnDiskCanPlaceAnotherOnDisk",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWComposeFromDisk::RunTest(const FString& Parameters)
{
	const FString Folder = FPaths::ConvertRelativePathToFull(
		FPaths::ProjectIntermediateDir() / TEXT("UWComposeTests"));
	IFileManager::Get().DeleteDirectory(*Folder, false, true);

	// The whole point, end to end: two files, one referring to the other by name, and a level that
	// comes out of them without anything but text on disk.
	UWWorldText::SaveToFile(MakeRoom(), UWWorldText::PathFor(TEXT("room"), Folder));

	FUWWorldDocument House;
	House.Metadata.WorldName = TEXT("House");
	House.Actors.Add(MakePlacement(TEXT("left"), TEXT("room"), FVector(-500.f, 0.f, 0.f)));
	House.Actors.Add(MakePlacement(TEXT("right"), TEXT("room"), FVector(500.f, 0.f, 0.f)));
	UWWorldText::SaveToFile(House, UWWorldText::PathFor(TEXT("house"), Folder));

	FUWWorldDocument Loaded;
	TestTrue(TEXT("The house loads"),
		UWWorldText::LoadFromFile(UWWorldText::PathFor(TEXT("house"), Folder), Loaded));
	TestEqual(TEXT("As two placements, not six actors"), Loaded.Actors.Num(), 2);

	TArray<FString> Problems;
	TestTrue(TEXT("And composes off the disk"),
		FUWDocumentComposer::Compose(Loaded, FUWDocumentComposer::FolderLoader(Folder), Problems));
	TestEqual(TEXT("Cleanly"), Problems.Num(), 0);
	TestEqual(TEXT("Into six actors"), Loaded.Actors.Num(), 6);
	TestNotNull(TEXT("With names that say where they came from"), Find(Loaded, TEXT("left/switch")));

	IFileManager::Get().DeleteDirectory(*Folder, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWShippedExamples,
	"UEWorlds.Creator.WorldText.TheExamplesInContentWorldsAreRealDocuments",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWShippedExamples::RunTest(const FString& Parameters)
{
	// Content/Worlds/room and house are what the documentation points at. A hand-written example
	// that has quietly stopped parsing is worse than no example, so it is checked like code.
	const FString Folder = UWWorldText::DefaultFolder();

	FUWWorldDocument House;
	if (!UWWorldText::LoadFromFile(UWWorldText::PathFor(TEXT("house"), Folder), House))
	{
		AddError(TEXT("Content/Worlds/house.uworld.json did not load"));
		return false;
	}

	TestEqual(TEXT("The house is two placements"), House.Actors.Num(), 2);
	TestEqual(TEXT("Both of the same room"),
		FUWDocumentComposer::DirectReferences(House).Num(), 1);

	TArray<FString> Problems;
	TestTrue(TEXT("It composes"),
		FUWDocumentComposer::Compose(House, FUWDocumentComposer::FolderLoader(Folder), Problems));
	TestEqual(TEXT("Cleanly"), Problems.Num(), 0);
	TestEqual(TEXT("Into two rooms' worth of actors"), House.Actors.Num(), 6);

	const FUWActorRecord* NorthDoor = Find(House, TEXT("north/door"));
	const FUWActorRecord* SouthDoor = Find(House, TEXT("south/door"));
	TestNotNull(TEXT("The north door is there"), NorthDoor);
	TestNotNull(TEXT("So is the south one"), SouthDoor);
	if (!NorthDoor || !SouthDoor)
	{
		return false;
	}

	// The point of the example: one file says the south door is locked, and only the south door is.
	TestFalse(TEXT("The north door is open for business"),
		NorthDoor->Properties[TEXT("bLocked")].GetBool());
	TestTrue(TEXT("The south door is locked by an override"),
		SouthDoor->Properties[TEXT("bLocked")].GetBool());
	TestEqual(TEXT("And its switch was overridden too"),
		Find(House, TEXT("south/switch"))->Properties[TEXT("SwitchType")].GetString(),
		FString(TEXT("OneShot")));
	TestEqual(TEXT("While the north switch was not"),
		Find(House, TEXT("north/switch"))->Properties[TEXT("SwitchType")].GetString(),
		FString(TEXT("Toggle")));

	// Attachment and wiring survive the move into the parent document.
	TestEqual(TEXT("The door still hangs on its own frame"),
		SouthDoor->ParentActorID, FString(TEXT("south/frame")));
	TestEqual(TEXT("Both rooms brought their wiring"), House.Connections.Num(), 2);

	// A root moves with the instance; a child stays where its parent put it.
	TestTrue(TEXT("The south room stands where the house put it"),
		Find(House, TEXT("south/frame"))->Location.Equals(FVector(0.f, -2000.f, 0.f), 0.01f));
	TestTrue(TEXT("And its door is still 100 above its frame, not 100 above the world"),
		SouthDoor->Location.Equals(FVector(0.f, 0.f, 100.f), 0.01f));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
