// Copyright NALWorlds Team. All Rights Reserved.

#include "E2E/UWCoopE2EHarness.h"

// World serializer (UWCreator private dep — already in UWGameplay.Build.cs)
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"

// Engine utilities
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

// JSON (Json + JsonUtilities already in UWGameplay.Build.cs private deps)
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWCoopE2EHarness, Log, All);

// =============================================================================
// ParseE2EArgs
// =============================================================================

bool UUWCoopE2EHarness::ParseE2EArgs()
{
	const TCHAR* CmdLine = FCommandLine::Get();

	// E2E mode requires -E2ERole to be present.
	if (!FParse::Value(CmdLine, TEXT("E2ERole="), E2ERole))
	{
		bIsE2EActive = false;
		return false;
	}

	bIsE2EActive = true;

	FParse::Value(CmdLine, TEXT("E2EWorld="),   E2EWorldPath);
	FParse::Value(CmdLine, TEXT("E2EResult="),  E2EResultPath);
	FParse::Value(CmdLine, TEXT("E2EConnect="), E2EConnect);
	FParse::Value(CmdLine, TEXT("E2EMode="),    E2EMode);

	// Port — parse as string then convert to avoid FParse::Value(int) overload issues.
	FString PortStr;
	if (FParse::Value(CmdLine, TEXT("E2EPort="), PortStr))
	{
		const int32 Parsed = FCString::Atoi(*PortStr);
		E2EPort = (Parsed > 0) ? Parsed : 7777;
	}

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("E2E args parsed — Role=%s World=%s Result=%s Port=%d Connect=%s Mode=%s"),
		*E2ERole, *E2EWorldPath, *E2EResultPath, E2EPort, *E2EConnect, *E2EMode);

	return true;
}

// =============================================================================
// LoadWorldFromFile
// =============================================================================

bool UUWCoopE2EHarness::LoadWorldFromFile(const FString& Path, UWorld* Into)
{
	if (!IsValid(Into))
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("LoadWorldFromFile: Into world is null or invalid."));
		return false;
	}

	if (Path.IsEmpty())
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("LoadWorldFromFile: Path is empty."));
		return false;
	}

	// -------------------------------------------------------------------------
	// Step 1: Read raw bytes from disk.
	// -------------------------------------------------------------------------
	TArray<uint8> Buffer;
	if (!FFileHelper::LoadFileToArray(Buffer, *Path))
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("LoadWorldFromFile: FFileHelper::LoadFileToArray failed for: %s"), *Path);
		return false;
	}

	if (Buffer.Num() == 0)
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("LoadWorldFromFile: File is empty: %s"), *Path);
		return false;
	}

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("LoadWorldFromFile: Read %d bytes from %s"), Buffer.Num(), *Path);

	// -------------------------------------------------------------------------
	// Step 2: Deserialize binary buffer to FUWWorldDocument.
	//         Auto-detects UWLD binary (magic 'UWLD') vs legacy JSON.
	// -------------------------------------------------------------------------
	FUWWorldDocument Document;
	if (!UUWWorldSerializer::BufferToDocument(Buffer, Document))
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("LoadWorldFromFile: BufferToDocument failed for: %s"), *Path);
		return false;
	}

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("LoadWorldFromFile: Document deserialized — %d actors, %d connections"),
		Document.Actors.Num(), Document.Connections.Num());

	// -------------------------------------------------------------------------
	// Step 3: Spawn actors and restore connections into the target world.
	//         Into is passed as WorldContextObject (GetWorldFromContextObject
	//         performs Cast<UWorld> first, so the world itself is valid here).
	// -------------------------------------------------------------------------
	if (!UUWWorldSerializer::DocumentToWorld(Into, Document))
	{
		UE_LOG(LogUWCoopE2EHarness, Error,
			TEXT("LoadWorldFromFile: DocumentToWorld failed for: %s"), *Path);
		return false;
	}

	UE_LOG(LogUWCoopE2EHarness, Log,
		TEXT("LoadWorldFromFile: World loaded successfully from %s "
		     "(%d actors, %d connections)"),
		*Path, Document.Actors.Num(), Document.Connections.Num());

	return true;
}

// =============================================================================
// WriteResult
// =============================================================================

void UUWCoopE2EHarness::WriteResult(const FString& Role, bool bConnected,
	bool bInteractionObserved, const FString& Verdict)
{
	// Always emit the machine-parseable sentinel — pipeline can scrape either
	// the log or the JSON file, whichever is more convenient.
	UE_LOG(LogUWCoopE2EHarness, Log, TEXT("E2E_RESULT: %s"), *Verdict);

	// Build JSON: { role, connected, interaction_observed, verdict, mode }
	const TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
	Json->SetStringField(TEXT("role"),                 Role);
	Json->SetBoolField(  TEXT("connected"),            bConnected);
	Json->SetBoolField(  TEXT("interaction_observed"), bInteractionObserved);
	Json->SetStringField(TEXT("verdict"),              Verdict);
	Json->SetStringField(TEXT("mode"),
		E2EMode.IsEmpty() ? TEXT("unknown") : E2EMode);

	FString JsonString;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonString);
	FJsonSerializer::Serialize(Json, Writer);

	UE_LOG(LogUWCoopE2EHarness, Log, TEXT("E2E result JSON: %s"), *JsonString);

	// Write to file when a result path is configured.
	if (!E2EResultPath.IsEmpty())
	{
		const FString ResultPath = FPaths::ConvertRelativePathToFull(E2EResultPath);
		const FString ResultDir  = FPaths::GetPath(ResultPath);

		if (!ResultDir.IsEmpty())
		{
			IFileManager::Get().MakeDirectory(*ResultDir, /*Tree=*/true);
		}

		if (FFileHelper::SaveStringToFile(JsonString, *ResultPath))
		{
			UE_LOG(LogUWCoopE2EHarness, Log,
				TEXT("E2E result written to: %s"), *ResultPath);
		}
		else
		{
			UE_LOG(LogUWCoopE2EHarness, Warning,
				TEXT("WriteResult: failed to write result file: %s"), *ResultPath);
		}
	}
}

// =============================================================================
// RunHostFlow / RunClientFlow  (Task 8 forward-placeholders)
// =============================================================================

void UUWCoopE2EHarness::RunHostFlow()
{
	// STUB: Task 8 will replace this body with a real listen-NetDriver host path:
	//   - Create listen UWorld
	//   - Initialize UIpNetDriver on E2EPort
	//   - Call LoadWorldFromFile(E2EWorldPath, HostWorld)
	//   - Accept client connection, coordinate interaction, collect result
	//   - Call WriteResult("host", true, bInteractionObserved, "PASS_SOCKETS")
	//
	// This stub is intentional and NOT exercised by Task 7 tests.
	UE_LOG(LogUWCoopE2EHarness, Warning,
		TEXT("RunHostFlow: UNIMPLEMENTED — Task 8 will add real NetDriver host path."));
	WriteResult(TEXT("host"), false, false, TEXT("UNIMPLEMENTED_TASK8"));
}

void UUWCoopE2EHarness::RunClientFlow()
{
	// STUB: Task 8 will replace this body with a real socket client path:
	//   - Create client UWorld
	//   - Connect UIpNetDriver to E2EConnect address
	//   - Perform player interaction, collect observable state
	//   - Call WriteResult("client", true, bInteractionObserved, "PASS_SOCKETS")
	//
	// This stub is intentional and NOT exercised by Task 7 tests.
	UE_LOG(LogUWCoopE2EHarness, Warning,
		TEXT("RunClientFlow: UNIMPLEMENTED — Task 8 will add real NetDriver client path."));
	WriteResult(TEXT("client"), false, false, TEXT("UNIMPLEMENTED_TASK8"));
}
