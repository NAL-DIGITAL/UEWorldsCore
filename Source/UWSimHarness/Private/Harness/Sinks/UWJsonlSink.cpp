// Copyright NALWorlds Team. All Rights Reserved.

#include "Harness/Sinks/UWJsonlSink.h"

#include "UWSimHarnessModule.h"         // LogUWSimHarness
#include "UWSimulationCsvHelper.h"    // ResolveContentPath — pass-through for absolute paths
#include "HAL/FileManager.h"           // IFileManager::Get()
#include "Misc/Paths.h"                // FPaths::ProjectSavedDir / ConvertRelativePathToFull
#include "Serialization/JsonWriter.h"  // TJsonWriterFactory, TCondensedJsonPrintPolicy

// ---------------------------------------------------------------------------
// Helpers — key sorting
// ---------------------------------------------------------------------------

TArray<FName> FUWJsonlSink::SortedKeys(const TMap<FName, float>& Map)
{
	TArray<FName> Keys;
	Map.GetKeys(Keys);
	Keys.Sort([](const FName& A, const FName& B)
	{
		return A.ToString() < B.ToString();
	});
	return Keys;
}

TArray<FName> FUWJsonlSink::SortedKeys(const TMap<FName, FString>& Map)
{
	TArray<FName> Keys;
	Map.GetKeys(Keys);
	Keys.Sort([](const FName& A, const FName& B)
	{
		return A.ToString() < B.ToString();
	});
	return Keys;
}

// ---------------------------------------------------------------------------
// Construction / destruction
// ---------------------------------------------------------------------------

FUWJsonlSink::FUWJsonlSink(const FString& RunLabel)
{
	// Build absolute path: <ProjectSaved>/SimHarness/<RunLabel>.jsonl
	const FString RawPath = FPaths::Combine(
		FPaths::ProjectSavedDir(),
		TEXT("SimHarness"),
		RunLabel + TEXT(".jsonl"));

	// FPaths::ProjectSavedDir() can be relative in some contexts; make it absolute.
	// ResolveContentPath is a no-op for already-absolute paths — satisfy the convention.
	FilePath = FUWSimulationCsvHelper::ResolveContentPath(
		FPaths::ConvertRelativePathToFull(RawPath));

	// Ensure the directory tree exists
	const FString Dir = FPaths::GetPath(FilePath);
	IFileManager::Get().MakeDirectory(*Dir, /*Tree=*/true);

	// Open the file writer — truncate on open so each sink instance is self-contained.
	// This guarantees deterministic output: two identical runs produce identical files.
	FileWriter = IFileManager::Get().CreateFileWriter(*FilePath, /*Flags=*/0);

	if (!FileWriter)
	{
		UE_LOG(LogUWSimHarness, Error,
			TEXT("[UWJsonlSink] Failed to open file for writing: %s"), *FilePath);
	}
}

FUWJsonlSink::~FUWJsonlSink()
{
	Flush();
}

// ---------------------------------------------------------------------------
// IUWSimEventSink — event
// ---------------------------------------------------------------------------

void FUWJsonlSink::OnEvent(const FUWSimEvent& Event)
{
	using FWriter = TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>;

	FString Line;
	TSharedRef<FWriter> W = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Line);

	W->WriteObjectStart();

	// Fixed-order header fields
	W->WriteValue(TEXT("kind"),          FString(TEXT("event")));
	W->WriteValue(TEXT("seq"),           Event.Seq);
	W->WriteRawJSONValue(TEXT("simHours"),      FString::SanitizeFloat(Event.SimHours, 1));
	W->WriteValue(TEXT("eventTag"),      Event.EventTag.ToString());
	W->WriteValue(TEXT("primaryActor"),  Event.PrimaryActor.ToString());
	W->WriteValue(TEXT("secondaryActor"),Event.SecondaryActor.ToString());
	W->WriteRawJSONValue(TEXT("locationX"),     FString::SanitizeFloat(Event.Location.X, 1));
	W->WriteRawJSONValue(TEXT("locationY"),     FString::SanitizeFloat(Event.Location.Y, 1));
	W->WriteRawJSONValue(TEXT("locationZ"),     FString::SanitizeFloat(Event.Location.Z, 1));

	// Sorted float payload
	W->WriteObjectStart(TEXT("floats"));
	for (const FName& Key : SortedKeys(Event.Floats))
	{
		W->WriteRawJSONValue(Key.ToString(), FString::SanitizeFloat(Event.Floats[Key], 1));
	}
	W->WriteObjectEnd();

	// Sorted string payload
	W->WriteObjectStart(TEXT("strings"));
	for (const FName& Key : SortedKeys(Event.Strings))
	{
		W->WriteValue(Key.ToString(), Event.Strings[Key]);
	}
	W->WriteObjectEnd();

	W->WriteObjectEnd(); // root
	W->Close();

	WriteLine(Line);
}

// ---------------------------------------------------------------------------
// IUWSimEventSink — situation
// ---------------------------------------------------------------------------

void FUWJsonlSink::OnSituation(const FUWSimSituation& Situation)
{
	using FWriter = TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>;

	FString Line;
	TSharedRef<FWriter> W = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Line);

	W->WriteObjectStart();

	W->WriteValue(TEXT("kind"),         FString(TEXT("situation")));
	W->WriteRawJSONValue(TEXT("simHours"),     FString::SanitizeFloat(Situation.SimHours, 1));
	W->WriteValue(TEXT("situationTag"), Situation.SituationTag.ToString());
	W->WriteValue(TEXT("primaryActor"), Situation.PrimaryActor.ToString());

	W->WriteArrayStart(TEXT("witnesses"));
	for (const FName& Witness : Situation.Witnesses)
	{
		W->WriteValue(Witness.ToString());
	}
	W->WriteArrayEnd();

	W->WriteValue(TEXT("cause"),     Situation.Cause);
	W->WriteValue(TEXT("narrative"), Situation.Narrative);

	W->WriteObjectEnd(); // root
	W->Close();

	WriteLine(Line);
}

// ---------------------------------------------------------------------------
// IUWSimEventSink — tick metrics
// ---------------------------------------------------------------------------

void FUWJsonlSink::OnTick(const FUWSimMetrics& Metrics)
{
	using FWriter = TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>;

	FString Line;
	TSharedRef<FWriter> W = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Line);

	W->WriteObjectStart();

	W->WriteValue(TEXT("kind"),                    FString(TEXT("tick")));
	W->WriteRawJSONValue(TEXT("simHours"),                FString::SanitizeFloat(Metrics.SimHours, 1));
	W->WriteValue(TEXT("tick"),                    Metrics.Tick);
	W->WriteValue(TEXT("unscriptedSituationCount"),Metrics.UnscriptedSituationCount);
	W->WriteRawJSONValue(TEXT("goapPlanDiversity"),       FString::SanitizeFloat(Metrics.GoapPlanDiversity, 1));
	W->WriteRawJSONValue(TEXT("socialLoopActivity"),      FString::SanitizeFloat(Metrics.SocialLoopActivity, 1));
	W->WriteRawJSONValue(TEXT("reputationSpread"),        FString::SanitizeFloat(Metrics.ReputationSpread, 1));
	W->WriteRawJSONValue(TEXT("unmetNeedRatio"),          FString::SanitizeFloat(Metrics.UnmetNeedRatio, 1));
	W->WriteRawJSONValue(TEXT("emotionVolatility"),       FString::SanitizeFloat(Metrics.EmotionVolatility, 1));

	W->WriteObjectEnd(); // root
	W->Close();

	WriteLine(Line);
}

// ---------------------------------------------------------------------------
// Flush / close
// ---------------------------------------------------------------------------

void FUWJsonlSink::Flush()
{
	if (FileWriter)
	{
		FileWriter->Flush();
		delete FileWriter;
		FileWriter = nullptr;
	}
}

// ---------------------------------------------------------------------------
// Internal helpers
// ---------------------------------------------------------------------------

void FUWJsonlSink::WriteLine(const FString& Line)
{
	if (!FileWriter || FileWriter->IsError())
	{
		return;
	}

	// Append LF after the JSON object to form a valid JSONL record.
	const FString WithLF = Line + TEXT("\n");

	// Convert TCHAR → UTF-8 bytes for the raw archive.
	FTCHARToUTF8 UTF8(*WithLF);
	FileWriter->Serialize(
		const_cast<ANSICHAR*>(UTF8.Get()),
		static_cast<int64>(UTF8.Length()));
}
