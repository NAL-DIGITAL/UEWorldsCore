// Copyright NALWorlds Team. All Rights Reserved.
//
// NOTE: The UWAI module must depend on ProceduralDungeon.
// Add "ProceduralDungeon" to PrivateDependencyModuleNames in UWAI.Build.cs:
//
//   PrivateDependencyModuleNames.AddRange(new string[]
//   {
//       ...
//       "ProceduralDungeon",
//   });

#include "AI/UWDungeonGenerator.h"
#include "Core/UWContentPool.h"
#include "Core/UWContentSelector.h"
#include "Core/UWPacingCurve.h"
#include "RoomData.h"
#include "UWAI.h"

AUWDungeonGenerator::AUWDungeonGenerator()
{
	TargetRoomCount = 15;
	MinValidRoomCount = 3;
	CurrentRoomCount = 0;
}

// ---------------------------------------------------------------------------
// ADungeonGeneratorBase override: reset counter before each generation attempt
// ---------------------------------------------------------------------------

void AUWDungeonGenerator::OnPreGeneration_Implementation()
{
	Super::OnPreGeneration_Implementation();
	CurrentRoomCount = 0;
}

// ---------------------------------------------------------------------------
// ChooseFirstRoomData: pick a room at Progress=0 (beginning, low intensity)
// ---------------------------------------------------------------------------

URoomData* AUWDungeonGenerator::ChooseFirstRoomData_Implementation(FRoomTransform& Transform)
{
	URoomData* Room = SelectRoom(0.0f);
	if (Room)
	{
		CurrentRoomCount++;
		UE_LOG(LogUWAI, Log, TEXT("UWDungeonGenerator: First room selected [%s], count=%d"),
			*Room->GetName(), CurrentRoomCount);
	}
	else
	{
		UE_LOG(LogUWAI, Warning, TEXT("UWDungeonGenerator: Failed to select first room. "
			"Check that RoomPool is assigned and entries reference valid URoomData assets."));
	}
	return Room;
}

// ---------------------------------------------------------------------------
// ChooseNextRoomData: progress-based room selection
// ---------------------------------------------------------------------------

URoomData* AUWDungeonGenerator::ChooseNextRoomData_Implementation(
	const URoomData* CurrentRoom,
	const TScriptInterface<IReadOnlyRoom>& CurrentRoomInstance,
	const FDoorDef& DoorData,
	int& DoorIndex)
{
	const float Progress = (TargetRoomCount > 1)
		? FMath::Clamp(static_cast<float>(CurrentRoomCount) / static_cast<float>(TargetRoomCount - 1), 0.0f, 1.0f)
		: 1.0f;

	URoomData* Room = SelectRoom(Progress);
	if (Room)
	{
		CurrentRoomCount++;
		UE_LOG(LogUWAI, Verbose, TEXT("UWDungeonGenerator: Room %d/%d selected [%s] at progress=%.2f"),
			CurrentRoomCount, TargetRoomCount, *Room->GetName(), Progress);
	}
	else
	{
		UE_LOG(LogUWAI, Warning, TEXT("UWDungeonGenerator: Failed to select room at progress=%.2f (count=%d/%d)"),
			Progress, CurrentRoomCount, TargetRoomCount);
	}

	// Let ProceduralDungeon pick a random compatible door index
	DoorIndex = -1;
	return Room;
}

// ---------------------------------------------------------------------------
// ContinueToAddRoom: generate until we reach TargetRoomCount
// ---------------------------------------------------------------------------

bool AUWDungeonGenerator::ContinueToAddRoom_Implementation()
{
	return CurrentRoomCount < TargetRoomCount;
}

// ---------------------------------------------------------------------------
// IsValidDungeon: require at least MinValidRoomCount rooms
// ---------------------------------------------------------------------------

bool AUWDungeonGenerator::IsValidDungeon_Implementation()
{
	const bool bValid = CurrentRoomCount >= MinValidRoomCount;
	UE_LOG(LogUWAI, Log, TEXT("UWDungeonGenerator: IsValidDungeon=%s (rooms=%d, min=%d, target=%d)"),
		bValid ? TEXT("true") : TEXT("false"), CurrentRoomCount, MinValidRoomCount, TargetRoomCount);
	return bValid;
}

// ---------------------------------------------------------------------------
// SelectRoom: core selection logic using PacingCurve or random fallback
// ---------------------------------------------------------------------------

URoomData* AUWDungeonGenerator::SelectRoom(float Progress)
{
	if (!RoomPool)
	{
		UE_LOG(LogUWAI, Warning, TEXT("UWDungeonGenerator::SelectRoom: RoomPool is null"));
		return nullptr;
	}

	if (RoomPool->Entries.IsEmpty())
	{
		UE_LOG(LogUWAI, Warning, TEXT("UWDungeonGenerator::SelectRoom: RoomPool has no entries"));
		return nullptr;
	}

	FUWContentEntry SelectedEntry;

	if (PacingCurve)
	{
		// Pacing-aware selection: intensity-weighted based on progress
		SelectedEntry = UUWPacingCurve::SelectForProgress(
			RoomPool, RequiredRoomTags, PacingCurve, Progress);

		UE_LOG(LogUWAI, Verbose, TEXT("UWDungeonGenerator: Pacing selection at progress=%.2f, intensity=%.2f"),
			Progress, SelectedEntry.IntensityScore);
	}
	else
	{
		// Random fallback: query by tags, then weighted random
		TArray<FUWContentEntry> Candidates = UUWContentSelector::Query(
			RoomPool, RequiredRoomTags, ExcludeRoomTags);

		if (Candidates.IsEmpty())
		{
			UE_LOG(LogUWAI, Warning,
				TEXT("UWDungeonGenerator::SelectRoom: No entries match required/exclude tags. "
				     "Falling back to full pool."));
			// Last-resort: pick from all entries
			SelectedEntry = UUWContentSelector::SelectRandom(RoomPool->Entries);
		}
		else
		{
			SelectedEntry = UUWContentSelector::SelectRandom(Candidates);
		}
	}

	// Resolve the soft reference to a URoomData*
	UObject* ResolvedAsset = SelectedEntry.Asset.LoadSynchronous();
	if (!ResolvedAsset)
	{
		UE_LOG(LogUWAI, Warning,
			TEXT("UWDungeonGenerator::SelectRoom: Selected entry has null or unloadable Asset."));
		return nullptr;
	}

	URoomData* RoomData = Cast<URoomData>(ResolvedAsset);
	if (!RoomData)
	{
		UE_LOG(LogUWAI, Warning,
			TEXT("UWDungeonGenerator::SelectRoom: Asset [%s] is not a URoomData (actual class: %s). Skipping."),
			*ResolvedAsset->GetName(), *ResolvedAsset->GetClass()->GetName());
		return nullptr;
	}

	return RoomData;
}
