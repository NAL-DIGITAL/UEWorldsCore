// Copyright NALWorlds Team. All Rights Reserved.
//
// UWSimulationCsvHelper — load CSV files into transient UDataTables at runtime
// without requiring editor-time .uasset DataTable creation.
//
// The simulation subsystems use this as a fallback when their configured
// DataTable asset is empty but a CSV path is provided in UWSimulationSettings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"

class UScriptStruct;

class UWSIMULATION_API FUWSimulationCsvHelper
{
public:
	/**
	 * Build an in-memory UDataTable from a CSV file on disk.
	 *
	 * @param CsvPath     Absolute path or project-relative (FPaths::ProjectContentDir() + path).
	 * @param RowStruct   UScriptStruct describing each row (e.g., FUWProcessDef::StaticStruct()).
	 * @param Outer       Outer object for the transient table (use a subsystem or GetTransientPackage()).
	 * @return            Newly constructed transient UDataTable, or nullptr on failure.
	 */
	static UDataTable* CreateTransientTableFromCsv(const FString& CsvPath,
	                                               UScriptStruct* RowStruct,
	                                               UObject* Outer);

	/** Resolve CsvPath against project Content dir if it's not already absolute. */
	static FString ResolveContentPath(const FString& CsvPath);
};
