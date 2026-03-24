// Copyright NALWorlds Team. All Rights Reserved.

/**
 * Tests for the HTTP API request/response structures used by UWEditorHttpServer.
 * These tests validate the JSON parsing and formatting logic without requiring
 * a running HTTP server.
 */

#include "Misc/AutomationTest.h"
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWHttpApiSpec, "UEWorlds.Creator.HttpApi",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FUWHttpApiSpec)

void FUWHttpApiSpec::Define()
{
	Describe(TEXT("SpawnRequest"), [this]()
	{
		It(TEXT("should parse valid spawn request JSON"), [this]()
		{
			FString Json = TEXT(R"({"classPath":"/Script/UWObjects.UWSwitch","location":{"x":100,"y":200,"z":50}})");

			TSharedPtr<FJsonObject> Obj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
			bool bParsed = FJsonSerializer::Deserialize(Reader, Obj);

			TestTrue(TEXT("JSON parsed"), bParsed);
			TestNotNull(TEXT("Object not null"), Obj.Get());
			if (Obj.IsValid())
			{
				TestEqual(TEXT("classPath"), Obj->GetStringField(TEXT("classPath")),
					FString(TEXT("/Script/UWObjects.UWSwitch")));

				const TSharedPtr<FJsonObject>* LocationObj;
				if (Obj->TryGetObjectField(TEXT("location"), LocationObj))
				{
					TestEqual(TEXT("location.x"), (*LocationObj)->GetNumberField(TEXT("x")), 100.0);
					TestEqual(TEXT("location.y"), (*LocationObj)->GetNumberField(TEXT("y")), 200.0);
					TestEqual(TEXT("location.z"), (*LocationObj)->GetNumberField(TEXT("z")), 50.0);
				}
			}
		});

		It(TEXT("should parse spawn request with properties"), [this]()
		{
			FString Json = TEXT(R"({
				"classPath":"/Script/UWObjects.UWDoor",
				"location":{"x":0,"y":0,"z":0},
				"properties":{
					"DoorType":{"type":"string","value":"Slide"},
					"OpenTime":{"type":"float","value":"1.5"},
					"bLocked":{"type":"string","value":"true"}
				}
			})");

			TSharedPtr<FJsonObject> Obj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
			bool bParsed = FJsonSerializer::Deserialize(Reader, Obj);

			TestTrue(TEXT("JSON parsed"), bParsed);
			if (Obj.IsValid())
			{
				const TSharedPtr<FJsonObject>* PropsObj;
				if (Obj->TryGetObjectField(TEXT("properties"), PropsObj))
				{
					TestTrue(TEXT("DoorType exists"), (*PropsObj)->HasField(TEXT("DoorType")));
					TestTrue(TEXT("OpenTime exists"), (*PropsObj)->HasField(TEXT("OpenTime")));
					TestTrue(TEXT("bLocked exists"), (*PropsObj)->HasField(TEXT("bLocked")));
				}
			}
		});

		It(TEXT("should reject invalid JSON"), [this]()
		{
			FString Json = TEXT("{broken json!!! not valid}");

			TSharedPtr<FJsonObject> Obj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
			bool bParsed = FJsonSerializer::Deserialize(Reader, Obj);

			TestFalse(TEXT("Invalid JSON not parsed"), bParsed);
		});
	});

	Describe(TEXT("ConnectRequest"), [this]()
	{
		It(TEXT("should parse connect request with camelCase keys"), [this]()
		{
			FString Json = TEXT(R"({"sourceId":"Switch_0","targetId":"Door_0"})");

			TSharedPtr<FJsonObject> Obj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
			bool bParsed = FJsonSerializer::Deserialize(Reader, Obj);

			TestTrue(TEXT("Parsed"), bParsed);
			if (Obj.IsValid())
			{
				TestEqual(TEXT("sourceId"), Obj->GetStringField(TEXT("sourceId")),
					FString(TEXT("Switch_0")));
				TestEqual(TEXT("targetId"), Obj->GetStringField(TEXT("targetId")),
					FString(TEXT("Door_0")));
			}
		});
	});

	Describe(TEXT("BatchRequest"), [this]()
	{
		It(TEXT("should parse batch command array"), [this]()
		{
			FString Json = TEXT(R"({
				"commands":[
					{"action":"spawn","classPath":"/Script/UWObjects.UWPickup","location":{"x":100,"y":0,"z":50}},
					{"action":"spawn","classPath":"/Script/UWObjects.UWCounter","location":{"x":200,"y":0,"z":50}},
					{"action":"connect","sourceId":"Actor_0","targetId":"Actor_1"}
				]
			})");

			TSharedPtr<FJsonObject> Obj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
			bool bParsed = FJsonSerializer::Deserialize(Reader, Obj);

			TestTrue(TEXT("Parsed"), bParsed);
			if (Obj.IsValid())
			{
				const TArray<TSharedPtr<FJsonValue>>* Commands;
				if (Obj->TryGetArrayField(TEXT("commands"), Commands))
				{
					TestEqual(TEXT("3 commands"), Commands->Num(), 3);

					if (Commands->Num() >= 3)
					{
						auto Cmd0 = (*Commands)[0]->AsObject();
						TestEqual(TEXT("First action is spawn"),
							Cmd0->GetStringField(TEXT("action")), FString(TEXT("spawn")));

						auto Cmd2 = (*Commands)[2]->AsObject();
						TestEqual(TEXT("Third action is connect"),
							Cmd2->GetStringField(TEXT("action")), FString(TEXT("connect")));
					}
				}
			}
		});
	});

	Describe(TEXT("LocationFormat"), [this]()
	{
		It(TEXT("should accept object format for location"), [this]()
		{
			FString Json = TEXT(R"({"location":{"x":100,"y":200,"z":300}})");

			TSharedPtr<FJsonObject> Obj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
			FJsonSerializer::Deserialize(Reader, Obj);

			if (Obj.IsValid())
			{
				const TSharedPtr<FJsonObject>* LocationObj;
				bool bIsObject = Obj->TryGetObjectField(TEXT("location"), LocationObj);
				TestTrue(TEXT("Location is object"), bIsObject);
			}
		});

		It(TEXT("should parse rotation as object"), [this]()
		{
			FString Json = TEXT(R"({"rotation":{"x":0,"y":90,"z":0}})");

			TSharedPtr<FJsonObject> Obj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
			FJsonSerializer::Deserialize(Reader, Obj);

			if (Obj.IsValid())
			{
				const TSharedPtr<FJsonObject>* RotObj;
				bool bIsObject = Obj->TryGetObjectField(TEXT("rotation"), RotObj);
				TestTrue(TEXT("Rotation is object"), bIsObject);
				if (bIsObject)
				{
					TestEqual(TEXT("Yaw is 90"), (*RotObj)->GetNumberField(TEXT("y")), 90.0);
				}
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
