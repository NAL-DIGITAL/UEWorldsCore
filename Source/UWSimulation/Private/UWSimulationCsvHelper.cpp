// Copyright NALWorlds Team. All Rights Reserved.

#include "UWSimulationCsvHelper.h"

#include "Engine/DataTable.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "DataTableUtils.h"

FString FUWSimulationCsvHelper::ResolveContentPath(const FString& CsvPath)
{
	if (CsvPath.IsEmpty())
	{
		return FString();
	}
	if (FPaths::IsRelative(CsvPath))
	{
		return FPaths::Combine(FPaths::ProjectContentDir(), CsvPath);
	}
	return CsvPath;
}

UDataTable* FUWSimulationCsvHelper::CreateTransientTableFromCsv(
	const FString& CsvPath,
	UScriptStruct* RowStruct,
	UObject* Outer)
{
	if (CsvPath.IsEmpty() || !RowStruct)
	{
		return nullptr;
	}

	const FString FullPath = ResolveContentPath(CsvPath);
	if (!FPaths::FileExists(FullPath))
	{
		UE_LOG(LogTemp, Verbose,
			TEXT("[UWSim] CSV file not found at %s — skipping CSV fallback load."),
			*FullPath);
		return nullptr;
	}

	FString CsvText;
	if (!FFileHelper::LoadFileToString(CsvText, *FullPath))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[UWSim] Failed to read CSV file %s"), *FullPath);
		return nullptr;
	}

	if (!Outer)
	{
		Outer = GetTransientPackage();
	}

	// Construct a unique-name transient DataTable.
	const FString TableName = FString::Printf(
		TEXT("CsvTable_%s_%d"),
		*RowStruct->GetName(),
		(int32)(FPlatformTime::Cycles() & 0x7fffffff));

	UDataTable* Table = NewObject<UDataTable>(
		Outer, *TableName, RF_Transient);
	if (!Table)
	{
		return nullptr;
	}

	Table->RowStruct = RowStruct;

	// CreateTableFromCSVString parses the CSV against the row struct and
	// returns a list of error strings (empty on success).
	const TArray<FString> Errors = Table->CreateTableFromCSVString(CsvText);
	if (Errors.Num() > 0)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[UWSim] CSV import for %s produced %d warnings (first: %s)"),
			*FullPath, Errors.Num(), *Errors[0]);
	}

	const int32 RowCount = Table->GetRowMap().Num();
	UE_LOG(LogTemp, Log,
		TEXT("[UWSim] Loaded %d rows from %s (struct=%s)"),
		RowCount, *FullPath, *RowStruct->GetName());

	return Table;
}
