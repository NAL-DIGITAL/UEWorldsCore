// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWSimulationSettings — project-wide configuration for the simulation subsystems.
// Lives under Project Settings > Game > UW Simulation. Lets level designers point
// the Process/Contagion/Reaction subsystems at their default DataTables without
// requiring per-world boilerplate; subsystems auto-load these on Initialize().
//
// Standard UDeveloperSettings pattern, matching UUWEconomySettings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UWSimulationSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "UW Simulation"))
class UWSIMULATION_API UUWSimulationSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UUWSimulationSettings()
	{
		CategoryName = TEXT("Game");
		SectionName = TEXT("UW Simulation");
	}

	/** Default DataTable of FUWProcessDef rows (rot, rust, heal, grow, ...). */
	UPROPERTY(Config, EditAnywhere, Category = "Defaults",
		meta = (AllowedClasses = "/Script/Engine.DataTable",
		        RequiredAssetDataTags = "RowStructure=/Script/UWSimulation.UWProcessDef"))
	FSoftObjectPath DefaultProcessTable;

	/** Default DataTable of FUWContagionDef rows (diseases, fire, rumors, ...). */
	UPROPERTY(Config, EditAnywhere, Category = "Defaults",
		meta = (AllowedClasses = "/Script/Engine.DataTable",
		        RequiredAssetDataTags = "RowStructure=/Script/UWSimulation.UWContagionDef"))
	FSoftObjectPath DefaultContagionTable;

	/** Default DataTable of FUWReactionDef rows (event-condition-action). */
	UPROPERTY(Config, EditAnywhere, Category = "Defaults",
		meta = (AllowedClasses = "/Script/Engine.DataTable",
		        RequiredAssetDataTags = "RowStructure=/Script/UWSimulation.UWReactionDef"))
	FSoftObjectPath DefaultReactionTable;

	/** Default DataTable for materials (UWMaterial). Optional — set if you want auto-load. */
	UPROPERTY(Config, EditAnywhere, Category = "Defaults",
		meta = (AllowedClasses = "/Script/Engine.DataTable"))
	FSoftObjectPath DefaultMaterialTable;

	/** Default DataTable for conditions (UWBio). Optional — set if you want auto-load. */
	UPROPERTY(Config, EditAnywhere, Category = "Defaults",
		meta = (AllowedClasses = "/Script/Engine.DataTable"))
	FSoftObjectPath DefaultConditionTable;

	// ---------------------------------------------------------------------
	// CSV fallback paths.
	// If a default DataTable above is unset but the matching CSV path below
	// resolves, the subsystem constructs a transient UDataTable from the CSV
	// at Initialize() time. Use absolute or project-relative paths.
	// Convenient for content pipelines that generate CSVs (see scripts/content_import).
	// ---------------------------------------------------------------------

	/** CSV fallback for process definitions. */
	UPROPERTY(Config, EditAnywhere, Category = "CSV Fallback")
	FString ProcessCsvPath = TEXT("Simulation/imports/DT_Processes_final.csv");

	/** CSV fallback for contagion definitions. */
	UPROPERTY(Config, EditAnywhere, Category = "CSV Fallback")
	FString ContagionCsvPath = TEXT("Simulation/imports/DT_Contagions_final.csv");

	/** CSV fallback for reaction definitions. */
	UPROPERTY(Config, EditAnywhere, Category = "CSV Fallback")
	FString ReactionCsvPath = TEXT("Simulation/imports/DT_Reactions_final.csv");

	/** CSV fallback for material definitions. */
	UPROPERTY(Config, EditAnywhere, Category = "CSV Fallback")
	FString MaterialCsvPath = TEXT("Simulation/imports/DT_Materials_final.csv");

	/** CSV fallback for condition definitions. */
	UPROPERTY(Config, EditAnywhere, Category = "CSV Fallback")
	FString ConditionCsvPath = TEXT("Simulation/imports/DT_Conditions_final.csv");

	/** CSV fallback for permanent trait definitions (mutations, lineage, perks). Sprint 1 C5+C6. */
	UPROPERTY(Config, EditAnywhere, Category = "CSV Fallback")
	FString TraitCsvPath = TEXT("Simulation/imports/DT_Traits_final.csv");

	/** CSV fallback for transient status effects (stunned, drunk, on_fire). Future UWStatusEffect subsystem reads from here. */
	UPROPERTY(Config, EditAnywhere, Category = "CSV Fallback")
	FString StatusCsvPath = TEXT("Simulation/imports/DT_Statuses_final.csv");

	/** Process subsystem tick rate (Hz). Default 2 Hz matches subsystem's internal default. */
	UPROPERTY(Config, EditAnywhere, Category = "Performance", meta = (ClampMin = "0.1", ClampMax = "60.0"))
	float ProcessTickRateHz = 2.0f;

	/** Contagion subsystem tick rate (Hz). Default 1 Hz matches subsystem's internal default. */
	UPROPERTY(Config, EditAnywhere, Category = "Performance", meta = (ClampMin = "0.1", ClampMax = "60.0"))
	float ContagionTickRateHz = 1.0f;

	/** When true, the three simulation subsystems auto-load their default tables on Initialize(). */
	UPROPERTY(Config, EditAnywhere, Category = "Defaults")
	bool bAutoLoadTablesOnInit = true;

	/** Singleton accessor — returns the CDO so callers always see the latest config-backed values. */
	UFUNCTION(BlueprintCallable, Category = "Settings")
	static const UUWSimulationSettings* Get();
};
