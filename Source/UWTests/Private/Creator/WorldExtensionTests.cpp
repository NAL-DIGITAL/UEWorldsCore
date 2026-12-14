// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#include "Creator/UWWorldFormat.h"
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldText.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Plugin-owned sections of a world document (FUWWorldDocument::Extensions).
 *
 * A section is authored content: a village's population is as much part of the world as its
 * doors. So the property that matters is not "it serialises" but "it survives every path a
 * document travels", including the one nobody tests by hand — a document written by an editor
 * WITH the owning plugin, opened by an editor WITHOUT it, and saved again. If the round trip
 * dropped unknown sections there, publishing a world from a machine that happens to have one
 * plugin disabled would quietly delete somebody's NPCs.
 *
 * The three formats all go through FJsonObjectConverter on the same struct, but they are three
 * separate code paths in practice (canonicalised text, a JSON string, a compressed UWLD buffer)
 * and each is checked here.
 */

namespace
{
	TSharedPtr<FJsonObject> MakeSection()
	{
		TSharedPtr<FJsonObject> Section = MakeShared<FJsonObject>();
		Section->SetStringField(TEXT("schema"), TEXT("uwlife.population/1"));
		Section->SetNumberField(TEXT("chapterSeed"), 90210);

		TSharedPtr<FJsonObject> Resident = MakeShared<FJsonObject>();
		Resident->SetStringField(TEXT("id"), TEXT("R_Miller"));
		Resident->SetNumberField(TEXT("dyeId"), 3);

		TArray<TSharedPtr<FJsonValue>> Residents;
		Residents.Add(MakeShared<FJsonValueObject>(Resident));
		Section->SetArrayField(TEXT("residents"), Residents);

		return Section;
	}

	/** The three facts a surviving section must still carry. */
	void CheckSection(FAutomationTestBase& Test, const FString& Where, const FUWWorldDocument& Document)
	{
		const TSharedPtr<FJsonObject> Section = Document.GetExtension(TEXT("uwlife.population"));
		if (!Test.TestTrue(Where + TEXT(": the section is present"), Section.IsValid()))
		{
			return;
		}

		Test.TestEqual(Where + TEXT(": schema"),
			Section->GetStringField(TEXT("schema")), FString(TEXT("uwlife.population/1")));
		Test.TestEqual(Where + TEXT(": chapterSeed"),
			static_cast<int32>(Section->GetNumberField(TEXT("chapterSeed"))), 90210);

		const TArray<TSharedPtr<FJsonValue>>* Residents = nullptr;
		if (Test.TestTrue(Where + TEXT(": residents survived as an array"),
			Section->TryGetArrayField(TEXT("residents"), Residents) && Residents && Residents->Num() == 1))
		{
			const TSharedPtr<FJsonObject>& First = (*Residents)[0]->AsObject();
			Test.TestEqual(Where + TEXT(": the resident's id"),
				First->GetStringField(TEXT("id")), FString(TEXT("R_Miller")));
			Test.TestEqual(Where + TEXT(": the resident's dye"),
				static_cast<int32>(First->GetNumberField(TEXT("dyeId"))), 3);
		}
	}

	FUWWorldDocument MakeDocument()
	{
		FUWWorldDocument Document;
		Document.Metadata.WorldName = TEXT("Hearthhold");
		Document.Metadata.FormatVersion = 1;

		FUWActorRecord Door;
		Door.ActorID = TEXT("Door_0");
		Door.ClassPath = TEXT("/Script/UWObjects.UWDoor");
		Document.Actors.Add(Door);

		Document.SetExtension(TEXT("uwlife.population"), MakeSection());
		return Document;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWWorldExtension_ApiTest,
	"UEWorlds.Creator.WorldExtensions.Api",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWWorldExtension_ApiTest::RunTest(const FString& Parameters)
{
	FUWWorldDocument Document;

	TestFalse(TEXT("a fresh document has no sections"), Document.HasExtension(TEXT("uwlife.population")));
	TestFalse(TEXT("GetExtension on an absent section is null, not an empty object"),
		Document.GetExtension(TEXT("uwlife.population")).IsValid());
	TestFalse(TEXT("removing an absent section reports nothing removed"),
		Document.RemoveExtension(TEXT("uwlife.population")));

	Document.SetExtension(TEXT("uwlife.population"), MakeSection());
	TestTrue(TEXT("the section is there once set"), Document.HasExtension(TEXT("uwlife.population")));

	// Replacing must replace, not merge: a second author's population is not an addition to
	// the first author's.
	TSharedPtr<FJsonObject> Replacement = MakeShared<FJsonObject>();
	Replacement->SetStringField(TEXT("schema"), TEXT("uwlife.population/2"));
	Document.SetExtension(TEXT("uwlife.population"), Replacement);
	TestEqual(TEXT("SetExtension replaces the whole section"),
		Document.GetExtension(TEXT("uwlife.population"))->GetStringField(TEXT("schema")),
		FString(TEXT("uwlife.population/2")));
	TestFalse(TEXT("and the replaced section's fields are gone"),
		Document.GetExtension(TEXT("uwlife.population"))->HasField(TEXT("residents")));

	// A null section removes, so a writer that has nothing to say needs one call site.
	Document.SetExtension(TEXT("uwlife.population"), nullptr);
	TestFalse(TEXT("setting null removes the section"), Document.HasExtension(TEXT("uwlife.population")));

	// An empty name is not a section.
	Document.SetExtension(FString(), MakeSection());
	TestEqual(TEXT("an unnamed section is not stored"), Document.Extensions.Num(), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWWorldExtension_RoundTripTest,
	"UEWorlds.Creator.WorldExtensions.RoundTrip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWWorldExtension_RoundTripTest::RunTest(const FString& Parameters)
{
	const FUWWorldDocument Original = MakeDocument();

	// 1. Canonical text — the format a person reads and git diffs.
	{
		const FString Text = UWWorldText::ToText(Original);
		TestTrue(TEXT("the section appears in the text, as a real nested object and not an escaped string"),
			Text.Contains(TEXT("\"uwlife.population\"")) && Text.Contains(TEXT("\"R_Miller\"")));
		TestFalse(TEXT("the section is not written as an escaped JSON string"), Text.Contains(TEXT("\\\"")));

		FUWWorldDocument Loaded;
		if (TestTrue(TEXT("the text parses back"), UWWorldText::FromText(Text, Loaded)))
		{
			CheckSection(*this, TEXT("text"), Loaded);
		}

		// Stability: the whole point of the text format is that the same document is the
		// same bytes. A map iterating in insertion order would break exactly here.
		TestEqual(TEXT("text is byte-stable across a round trip"), UWWorldText::ToText(Loaded), Text);
	}

	// 2. JSON string.
	{
		const FString Json = UUWWorldSerializer::DocumentToJson(Original);
		TestFalse(TEXT("DocumentToJson produced something"), Json.IsEmpty());

		FUWWorldDocument Loaded;
		if (TestTrue(TEXT("JsonToDocument parses it"), UUWWorldSerializer::JsonToDocument(Json, Loaded)))
		{
			CheckSection(*this, TEXT("json"), Loaded);
		}
	}

	// 3. Compressed binary buffer — the format that goes down a wire.
	{
		TArray<uint8> Buffer;
		if (TestTrue(TEXT("DocumentToBuffer succeeds"), UUWWorldSerializer::DocumentToBuffer(Original, Buffer)))
		{
			FUWWorldDocument Loaded;
			if (TestTrue(TEXT("BufferToDocument parses it"), UUWWorldSerializer::BufferToDocument(Buffer, Loaded)))
			{
				CheckSection(*this, TEXT("buffer"), Loaded);
			}
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWWorldExtension_UnknownSectionSurvivesTest,
	"UEWorlds.Creator.WorldExtensions.UnknownSectionSurvives",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWWorldExtension_UnknownSectionSurvivesTest::RunTest(const FString& Parameters)
{
	// The scenario the whole design exists for: an editor that has never heard of the plugin
	// that wrote this section loads the document, edits something else entirely, and saves.
	// Nothing in this test knows what "somebody.else" means - that is the point.
	const FString Authored = TEXT(
		"{\n"
		"  \"metadata\": { \"worldName\": \"Hearthhold\", \"formatVersion\": 1 },\n"
		"  \"actors\": [ { \"actorID\": \"Door_0\", \"classPath\": \"/Script/UWObjects.UWDoor\" } ],\n"
		"  \"extensions\": {\n"
		"    \"somebody.else\": { \"keep\": \"me\", \"count\": 7, \"nested\": { \"deep\": true } }\n"
		"  }\n"
		"}\n");

	FUWWorldDocument Loaded;
	if (!TestTrue(TEXT("a document with an unknown section loads"), UWWorldText::FromText(Authored, Loaded)))
	{
		return false;
	}

	TestTrue(TEXT("the unknown section survived the load"), Loaded.HasExtension(TEXT("somebody.else")));

	// Edit something else, exactly as an unrelated editor would.
	FUWActorRecord Switch;
	Switch.ActorID = TEXT("Switch_0");
	Switch.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
	Loaded.Actors.Add(Switch);

	const FString Resaved = UWWorldText::ToText(Loaded);

	FUWWorldDocument Reloaded;
	if (!TestTrue(TEXT("the resaved document loads"), UWWorldText::FromText(Resaved, Reloaded)))
	{
		return false;
	}

	const TSharedPtr<FJsonObject> Section = Reloaded.GetExtension(TEXT("somebody.else"));
	if (!TestTrue(TEXT("the unknown section survived a save by an editor that does not understand it"),
		Section.IsValid()))
	{
		return false;
	}

	TestEqual(TEXT("its string field is intact"), Section->GetStringField(TEXT("keep")), FString(TEXT("me")));
	TestEqual(TEXT("its number field is intact"),
		static_cast<int32>(Section->GetNumberField(TEXT("count"))), 7);

	const TSharedPtr<FJsonObject>* Nested = nullptr;
	if (TestTrue(TEXT("its nested object is intact"), Section->TryGetObjectField(TEXT("nested"), Nested) && Nested))
	{
		TestTrue(TEXT("down to the leaf"), (*Nested)->GetBoolField(TEXT("deep")));
	}

	TestEqual(TEXT("and the edit that prompted the save is there too"), Reloaded.Actors.Num(), 2);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWWorldExtension_NegativeControlTest,
	"UEWorlds.Creator.WorldExtensions.NegativeControl",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWWorldExtension_NegativeControlTest::RunTest(const FString& Parameters)
{
	// Every assertion above compares a loaded document against what was written. All of them
	// would pass just as happily if BOTH sides were empty - if, say, the field were not
	// reflected and FJsonObjectConverter skipped it in both directions. So: prove the text
	// actually carries the payload, by looking for it in the bytes and by checking that a
	// document WITHOUT the section does not contain it.
	const FString WithSection = UWWorldText::ToText(MakeDocument());

	FUWWorldDocument Bare = MakeDocument();
	Bare.RemoveExtension(TEXT("uwlife.population"));
	const FString WithoutSection = UWWorldText::ToText(Bare);

	TestTrue(TEXT("the payload is in the text when the section is set"),
		WithSection.Contains(TEXT("R_Miller")));
	TestFalse(TEXT("and absent when it is not"), WithoutSection.Contains(TEXT("R_Miller")));
	TestNotEqual(TEXT("so the two documents do not serialise identically"), WithSection, WithoutSection);

	// And the reverse: text that never mentioned a section must not conjure one.
	FUWWorldDocument Loaded;
	TestTrue(TEXT("a document with no extensions block loads"),
		UWWorldText::FromText(WithoutSection, Loaded));
	TestEqual(TEXT("and has no sections"), Loaded.Extensions.Num(), 0);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
