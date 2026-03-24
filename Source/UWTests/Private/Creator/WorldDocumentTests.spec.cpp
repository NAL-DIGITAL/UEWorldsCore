// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWWorldDocumentSpec, "UEWorlds.Creator.WorldDocument",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	FUWWorldDocument CreateSampleDocument()
	{
		FUWWorldDocument Doc;
		Doc.Metadata.WorldName = TEXT("TestLevel");
		Doc.Metadata.Author = TEXT("UnitTest");
		Doc.Metadata.FormatVersion = 1;

		FUWActorRecord Switch;
		Switch.ActorID = TEXT("Switch_1");
		Switch.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
		Switch.Location = FVector(100.0, 200.0, 0.0);
		Switch.Rotation = FRotator(0.0, 90.0, 0.0);
		Switch.Scale = FVector(1.0, 1.0, 1.0);
		Switch.Properties.Add(TEXT("SwitchType"), FUWPropertyValue::FromString(TEXT("Toggle")));
		Doc.Actors.Add(Switch);

		FUWActorRecord Door;
		Door.ActorID = TEXT("Door_1");
		Door.ClassPath = TEXT("/Script/UWObjects.UWDoor");
		Door.Location = FVector(500.0, 200.0, 0.0);
		Door.Properties.Add(TEXT("DoorType"), FUWPropertyValue::FromString(TEXT("Swing")));
		Door.Properties.Add(TEXT("bLocked"), FUWPropertyValue::FromString(TEXT("true")));
		Door.Properties.Add(TEXT("OpenTime"), FUWPropertyValue::FromFloat(1.5f));
		Doc.Actors.Add(Door);

		FUWConnectionRecord Conn;
		Conn.SourceActorID = TEXT("Switch_1");
		Conn.TargetActorID = TEXT("Door_1");
		Conn.SignalName = TEXT("Activated");
		Doc.Connections.Add(Conn);

		return Doc;
	}

END_DEFINE_SPEC(FUWWorldDocumentSpec)

void FUWWorldDocumentSpec::Define()
{
	Describe(TEXT("RoundTrip"), [this]()
	{
		It(TEXT("should preserve all metadata through JSON round-trip"), [this]()
		{
			FUWWorldDocument Doc = CreateSampleDocument();
			FString Json = UUWWorldSerializer::DocumentToJson(Doc);

			FUWWorldDocument Parsed;
			bool bOk = UUWWorldSerializer::JsonToDocument(Json, Parsed);

			TestTrue(TEXT("Parse succeeded"), bOk);
			TestEqual(TEXT("WorldName"), Parsed.Metadata.WorldName, FString(TEXT("TestLevel")));
			TestEqual(TEXT("Author"), Parsed.Metadata.Author, FString(TEXT("UnitTest")));
			TestEqual(TEXT("FormatVersion"), Parsed.Metadata.FormatVersion, 1);
		});

		It(TEXT("should preserve actors with all properties through round-trip"), [this]()
		{
			FUWWorldDocument Doc = CreateSampleDocument();
			FString Json = UUWWorldSerializer::DocumentToJson(Doc);

			FUWWorldDocument Parsed;
			UUWWorldSerializer::JsonToDocument(Json, Parsed);

			TestEqual(TEXT("Actor count"), Parsed.Actors.Num(), 2);

			// Verify switch actor
			const FUWActorRecord* Switch = Parsed.FindActor(TEXT("Switch_1"));
			TestNotNull(TEXT("Switch found"), Switch);
			if (Switch)
			{
				TestEqual(TEXT("Switch class"), Switch->ClassPath, FString(TEXT("/Script/UWObjects.UWSwitch")));
				TestTrue(TEXT("Switch location"), Switch->Location.Equals(FVector(100.0, 200.0, 0.0), 0.01f));
				TestTrue(TEXT("Switch has SwitchType"), Switch->Properties.Contains(TEXT("SwitchType")));
			}

			// Verify door actor
			const FUWActorRecord* Door = Parsed.FindActor(TEXT("Door_1"));
			TestNotNull(TEXT("Door found"), Door);
			if (Door)
			{
				TestTrue(TEXT("Door has DoorType"), Door->Properties.Contains(TEXT("DoorType")));
				TestTrue(TEXT("Door has bLocked"), Door->Properties.Contains(TEXT("bLocked")));
				TestTrue(TEXT("Door has OpenTime"), Door->Properties.Contains(TEXT("OpenTime")));
			}
		});

		It(TEXT("should preserve connections through round-trip"), [this]()
		{
			FUWWorldDocument Doc = CreateSampleDocument();
			FString Json = UUWWorldSerializer::DocumentToJson(Doc);

			FUWWorldDocument Parsed;
			UUWWorldSerializer::JsonToDocument(Json, Parsed);

			TestEqual(TEXT("Connection count"), Parsed.Connections.Num(), 1);
			if (Parsed.Connections.Num() > 0)
			{
				TestEqual(TEXT("Source"), Parsed.Connections[0].SourceActorID, FString(TEXT("Switch_1")));
				TestEqual(TEXT("Target"), Parsed.Connections[0].TargetActorID, FString(TEXT("Door_1")));
				TestEqual(TEXT("Signal"), Parsed.Connections[0].SignalName, FString(TEXT("Activated")));
			}
		});

		It(TEXT("should preserve all property types"), [this]()
		{
			FUWWorldDocument Doc;
			FUWActorRecord Actor;
			Actor.ActorID = TEXT("PropTest");
			Actor.ClassPath = TEXT("/Script/UWObjects.UWSwitch");

			Actor.Properties.Add(TEXT("StringProp"), FUWPropertyValue::FromString(TEXT("Hello")));
			Actor.Properties.Add(TEXT("FloatProp"), FUWPropertyValue::FromFloat(3.14f));

			Doc.Actors.Add(Actor);

			FString Json = UUWWorldSerializer::DocumentToJson(Doc);
			FUWWorldDocument Parsed;
			UUWWorldSerializer::JsonToDocument(Json, Parsed);

			if (Parsed.Actors.Num() > 0)
			{
				auto& Props = Parsed.Actors[0].Properties;
				TestTrue(TEXT("String prop exists"), Props.Contains(TEXT("StringProp")));
				TestTrue(TEXT("Float prop exists"), Props.Contains(TEXT("FloatProp")));
			}
		});
	});

	Describe(TEXT("FindActor"), [this]()
	{
		It(TEXT("should find actor by ID"), [this]()
		{
			FUWWorldDocument Doc = CreateSampleDocument();
			const FUWActorRecord* Found = Doc.FindActor(TEXT("Door_1"));
			TestNotNull(TEXT("Found Door_1"), Found);
		});

		It(TEXT("should return null for nonexistent ID"), [this]()
		{
			FUWWorldDocument Doc = CreateSampleDocument();
			const FUWActorRecord* Found = Doc.FindActor(TEXT("Nonexistent"));
			TestNull(TEXT("Not found"), Found);
		});

		It(TEXT("should handle empty document"), [this]()
		{
			FUWWorldDocument Doc;
			const FUWActorRecord* Found = Doc.FindActor(TEXT("Anything"));
			TestNull(TEXT("Not found in empty doc"), Found);
		});
	});

	Describe(TEXT("GenerateActorID"), [this]()
	{
		It(TEXT("should generate unique IDs"), [this]()
		{
			FUWWorldDocument Doc;
			TSet<FString> GeneratedIDs;

			for (int32 i = 0; i < 20; ++i)
			{
				FString ID = Doc.GenerateActorID(TEXT("Test"));
				TestFalse(TEXT("ID is unique"), GeneratedIDs.Contains(ID));
				GeneratedIDs.Add(ID);

				FUWActorRecord Record;
				Record.ActorID = ID;
				Doc.Actors.Add(Record);
			}

			TestEqual(TEXT("20 unique IDs generated"), GeneratedIDs.Num(), 20);
		});

		It(TEXT("should use prefix in generated ID"), [this]()
		{
			FUWWorldDocument Doc;
			FString ID = Doc.GenerateActorID(TEXT("Switch"));
			TestTrue(TEXT("ID starts with prefix"), ID.Contains(TEXT("Switch")));
		});
	});

	Describe(TEXT("MultipleConnections"), [this]()
	{
		It(TEXT("should preserve multiple connections"), [this]()
		{
			FUWWorldDocument Doc;
			Doc.Metadata.WorldName = TEXT("MultiConn");

			for (int32 i = 0; i < 5; ++i)
			{
				FUWActorRecord Actor;
				Actor.ActorID = FString::Printf(TEXT("Actor_%d"), i);
				Actor.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
				Doc.Actors.Add(Actor);
			}

			// Connect 0->1, 0->2, 1->3, 2->4
			auto AddConn = [&Doc](const FString& Src, const FString& Tgt, const FString& Sig)
			{
				FUWConnectionRecord Conn;
				Conn.SourceActorID = Src;
				Conn.TargetActorID = Tgt;
				Conn.SignalName = Sig;
				Doc.Connections.Add(Conn);
			};

			AddConn(TEXT("Actor_0"), TEXT("Actor_1"), TEXT("Activated"));
			AddConn(TEXT("Actor_0"), TEXT("Actor_2"), TEXT("Activated"));
			AddConn(TEXT("Actor_1"), TEXT("Actor_3"), TEXT("Triggered"));
			AddConn(TEXT("Actor_2"), TEXT("Actor_4"), TEXT("Toggled"));

			FString Json = UUWWorldSerializer::DocumentToJson(Doc);
			FUWWorldDocument Parsed;
			UUWWorldSerializer::JsonToDocument(Json, Parsed);

			TestEqual(TEXT("4 connections preserved"), Parsed.Connections.Num(), 4);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
