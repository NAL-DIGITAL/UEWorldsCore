// Copyright NALWorlds Team. All Rights Reserved.
//
// FUWJsonlSink — deterministic JSONL file sink for the headless simulation harness.
//
// Each harness observation (event, situation, tick) is serialised as one compact
// JSON line and written to <ProjectSaved>/SimHarness/<RunLabel>.jsonl.
//
// Determinism guarantee: key order is fixed per record type
//   event:     kind → seq → simHours → eventTag → primaryActor → secondaryActor
//              → locationX/Y/Z → floats{sorted} → strings{sorted}
//   situation: kind → simHours → situationTag → primaryActor → witnesses → cause → narrative
//   tick:      kind → simHours → tick → unscriptedSituationCount → goapPlanDiversity
//              → socialLoopActivity → reputationSpread → unmetNeedRatio → emotionVolatility
// Map keys inside floats/strings objects are emitted in ascending lexicographic order.
// Given the same input values the output is byte-identical across runs.
//
// Usage:
//   FUWJsonlSink Sink(TEXT("MyRun"));
//   Sink.OnEvent(E);      // appends one line immediately
//   Sink.OnTick(M);       // appends one line immediately
//   Sink.Flush();         // flushes + closes the file writer

#pragma once

#include "CoreMinimal.h"
#include "Harness/UWSimInterfaces.h"

/**
 * Plain C++ (non-UObject) implementation of IUWSimEventSink that writes
 * one compact JSON line per record to a .jsonl file on disk.
 */
class UWSIMHARNESS_API FUWJsonlSink : public IUWSimEventSink
{
public:
	/**
	 * Opens (or creates) the output file.
	 * Path: <ProjectSaved>/SimHarness/<RunLabel>.jsonl
	 * The directory is created automatically if it does not exist.
	 * An existing file at that path is overwritten, ensuring each sink
	 * instance produces a self-contained, deterministic output.
	 */
	explicit FUWJsonlSink(const FString& RunLabel);

	/** Calls Flush() if the writer is still open. */
	virtual ~FUWJsonlSink();

	// -------------------------------------------------------------------------
	// IUWSimEventSink interface
	// -------------------------------------------------------------------------

	/** Serialises the event to one JSON line and writes it immediately. */
	virtual void OnEvent(const FUWSimEvent& Event) override;

	/** Serialises the situation to one JSON line and writes it immediately. */
	virtual void OnSituation(const FUWSimSituation& Situation) override;

	/** Serialises the tick metrics to one JSON line and writes it immediately. */
	virtual void OnTick(const FUWSimMetrics& Metrics) override;

	/** Flushes pending OS buffers and closes the file writer. Safe to call multiple times. */
	virtual void Flush() override;

	// -------------------------------------------------------------------------
	// Public accessors
	// -------------------------------------------------------------------------

	/** Absolute path to the .jsonl file being written. */
	FORCEINLINE FString GetFilePath() const { return FilePath; }

private:
	FString   FilePath;
	FArchive* FileWriter = nullptr;

	/** Writes Line + LF to the open archive. No-op if the writer is in error state. */
	void WriteLine(const FString& Line);

	/** Returns the keys of Map sorted in ascending lexicographic order. */
	static TArray<FName> SortedKeys(const TMap<FName, float>& Map);
	static TArray<FName> SortedKeys(const TMap<FName, FString>& Map);
};
