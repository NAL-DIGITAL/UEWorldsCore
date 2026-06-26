// Copyright NALWorlds Team. All Rights Reserved.

#include "UWEcoSimSubsystem.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Engine/NetDriver.h"
#include "TimerManager.h"
#include "Core/UWSimulationTags.h"

void UUWEcoSimSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UWorld* World = GetWorld())
	{
		// Only the server simulates ecology.
		if (World->IsNetMode(NM_Client))
		{
			return;
		}

		if (TickIntervalSec > 0.f)
		{
			World->GetTimerManager().SetTimer(
				TickTimer,
				FTimerDelegate::CreateUObject(this, &UUWEcoSimSubsystem::TickEcology),
				TickIntervalSec,
				/*bLoop=*/ true);
		}
	}
}

void UUWEcoSimSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickTimer);
	}

	Chunks.Reset();
	SpeciesRegistry.Reset();
	PredatorPreyPairs.Reset();

	Super::Deinitialize();
}

bool UUWEcoSimSubsystem::IsServerAuthority() const
{
	if (const UWorld* World = GetWorld())
	{
		return !World->IsNetMode(NM_Client);
	}
	return true;
}

void UUWEcoSimSubsystem::LoadSpeciesFromTable(UDataTable* SpeciesTable)
{
	if (!SpeciesTable)
	{
		return;
	}

	SpeciesRegistry.Reset();

	const UScriptStruct* RowStruct = SpeciesTable->GetRowStruct();
	if (!RowStruct || !RowStruct->IsChildOf(FUWSpeciesDef::StaticStruct()))
	{
		UE_LOG(LogTemp, Warning, TEXT("[UWEcoSim] LoadSpeciesFromTable: DataTable row struct must be FUWSpeciesDef."));
		return;
	}

	for (const TPair<FName, uint8*>& Row : SpeciesTable->GetRowMap())
	{
		if (const FUWSpeciesDef* Def = reinterpret_cast<const FUWSpeciesDef*>(Row.Value))
		{
			if (Def->SpeciesTag.IsValid())
			{
				SpeciesRegistry.Add(Def->SpeciesTag, *Def);
			}
		}
	}
}

void UUWEcoSimSubsystem::LoadPredatorPreyFromTable(UDataTable* PredatorPreyTable)
{
	if (!PredatorPreyTable)
	{
		return;
	}

	PredatorPreyPairs.Reset();

	const UScriptStruct* RowStruct = PredatorPreyTable->GetRowStruct();
	if (!RowStruct || !RowStruct->IsChildOf(FUWPredatorPreyPair::StaticStruct()))
	{
		UE_LOG(LogTemp, Warning, TEXT("[UWEcoSim] LoadPredatorPreyFromTable: DataTable row struct must be FUWPredatorPreyPair."));
		return;
	}

	for (const TPair<FName, uint8*>& Row : PredatorPreyTable->GetRowMap())
	{
		if (const FUWPredatorPreyPair* Pair = reinterpret_cast<const FUWPredatorPreyPair*>(Row.Value))
		{
			if (Pair->PredatorTag.IsValid() && Pair->PreyTag.IsValid())
			{
				PredatorPreyPairs.Add(*Pair);
			}
		}
	}
}

void UUWEcoSimSubsystem::SeedChunk(FIntVector ChunkCoord, FGameplayTag BiomeTag, FGameplayTag SpeciesTag, float InitialCount)
{
	if (!IsServerAuthority() || !SpeciesTag.IsValid())
	{
		return;
	}

	const FGameplayTag EffectiveBiome = BiomeTag.IsValid() ? BiomeTag : UWTags::Biome_Grassland.GetTag();

	FUWChunkPopulation* Found = Chunks.FindByPredicate([&](const FUWChunkPopulation& C)
	{
		return C.ChunkCoord == ChunkCoord;
	});

	if (!Found)
	{
		FUWChunkPopulation NewChunk;
		NewChunk.ChunkCoord = ChunkCoord;
		NewChunk.BiomeTag = EffectiveBiome;
		const int32 Idx = Chunks.Add(NewChunk);
		Found = &Chunks[Idx];
	}
	else if (Found->BiomeTag != EffectiveBiome && BiomeTag.IsValid())
	{
		// Last writer wins for biome reassignment.
		Found->BiomeTag = EffectiveBiome;
	}

	const int32 SpeciesIdx = FindSpeciesIndex(*Found, SpeciesTag);
	if (SpeciesIdx == INDEX_NONE)
	{
		Found->Species.Add(SpeciesTag);
		Found->Population.Add(FMath::Clamp(InitialCount, 0.f, MaxPopulationClamp));
	}
	else
	{
		Found->Population[SpeciesIdx] = FMath::Clamp(
			Found->Population[SpeciesIdx] + InitialCount, 0.f, MaxPopulationClamp);
	}
}

float UUWEcoSimSubsystem::GetPopulation(FIntVector ChunkCoord, FGameplayTag SpeciesTag) const
{
	const FUWChunkPopulation* Found = Chunks.FindByPredicate([&](const FUWChunkPopulation& C)
	{
		return C.ChunkCoord == ChunkCoord;
	});

	if (!Found)
	{
		return 0.f;
	}

	const int32 Idx = FindSpeciesIndex(*Found, SpeciesTag);
	return Idx == INDEX_NONE ? 0.f : Found->Population[Idx];
}

void UUWEcoSimSubsystem::GetAllChunks(TArray<FUWChunkPopulation>& OutChunks) const
{
	OutChunks = Chunks;
}

void UUWEcoSimSubsystem::ModifyPopulation(FIntVector ChunkCoord, FGameplayTag SpeciesTag, float Delta)
{
	if (!IsServerAuthority() || !SpeciesTag.IsValid())
	{
		return;
	}

	FUWChunkPopulation* Found = Chunks.FindByPredicate([&](const FUWChunkPopulation& C)
	{
		return C.ChunkCoord == ChunkCoord;
	});

	if (!Found)
	{
		return;
	}

	const int32 Idx = FindSpeciesIndex(*Found, SpeciesTag);
	if (Idx == INDEX_NONE)
	{
		// Allow adding a new species via positive delta only.
		if (Delta > 0.f)
		{
			Found->Species.Add(SpeciesTag);
			Found->Population.Add(FMath::Clamp(Delta, 0.f, MaxPopulationClamp));
		}
		return;
	}

	Found->Population[Idx] = FMath::Clamp(Found->Population[Idx] + Delta, 0.f, MaxPopulationClamp);
}

int32 UUWEcoSimSubsystem::FindSpeciesIndex(const FUWChunkPopulation& Chunk, const FGameplayTag& SpeciesTag) const
{
	const int32 Num = Chunk.Species.Num();
	for (int32 i = 0; i < Num; ++i)
	{
		if (Chunk.Species[i] == SpeciesTag)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

float UUWEcoSimSubsystem::ComputeCarryingCapacity(const FUWSpeciesDef& Def, const FGameplayTag& BiomeTag) const
{
	float Mult = 1.f;
	if (BiomeTag.IsValid())
	{
		if (const float* FoundMult = Def.HabitatPreference.Find(BiomeTag))
		{
			Mult = *FoundMult;
		}
		else
		{
			// Unfavored biome — heuristic: half capacity unless species has any preferences listed
			// in which case missing biome = strongly unfavored.
			Mult = Def.HabitatPreference.Num() > 0 ? 0.25f : 1.f;
		}
	}

	const float K = Def.BaseCarryingCapacity * FMath::Max(0.f, Mult);
	return FMath::Max(K, 1.f); // Avoid divide-by-zero in logistic term.
}

void UUWEcoSimSubsystem::TickEcology()
{
	if (!IsServerAuthority())
	{
		return;
	}

	// Game days advanced per tick = tickInterval(real sec) * gameHoursPerRealSec / 24
	const float DeltaGameDays = (TickIntervalSec * GameHoursPerRealSec) / 24.f;
	if (DeltaGameDays <= 0.f)
	{
		return;
	}

	for (FUWChunkPopulation& Chunk : Chunks)
	{
		IntegrateChunk(Chunk, DeltaGameDays);
	}
}

void UUWEcoSimSubsystem::IntegrateChunk(FUWChunkPopulation& Chunk, float DeltaGameDays)
{
	const int32 Num = Chunk.Species.Num();
	if (Num == 0)
	{
		return;
	}

	// Snapshot current populations to avoid intra-step coupling.
	TArray<float> CurrentPop = Chunk.Population;
	TArray<float> NewPop;
	NewPop.SetNumZeroed(Num);

	for (int32 i = 0; i < Num; ++i)
	{
		const FGameplayTag& SpeciesTag = Chunk.Species[i];
		const float X = CurrentPop[i];
		NewPop[i] = X;

		const FUWSpeciesDef* Def = SpeciesRegistry.Find(SpeciesTag);
		if (!Def)
		{
			continue;
		}

		const float K = ComputeCarryingCapacity(*Def, Chunk.BiomeTag);

		// Logistic growth (when X > K it becomes negative -> overshoot decay).
		const float dX_growth = Def->GrowthRate * X * (1.f - (X / K)) * DeltaGameDays;
		// Natural death.
		const float dX_death = -Def->DeathRate * X * DeltaGameDays;

		float dX_gain = 0.f;  // From eating prey.
		float dX_loss = 0.f;  // From being eaten.

		for (const FUWPredatorPreyPair& Pair : PredatorPreyPairs)
		{
			// This species is the predator.
			if (Pair.PredatorTag == SpeciesTag)
			{
				const int32 PreyIdx = FindSpeciesIndex(Chunk, Pair.PreyTag);
				if (PreyIdx != INDEX_NONE)
				{
					const float PreyPop = CurrentPop[PreyIdx];
					dX_gain += Pair.ConversionRate * X * PreyPop * DeltaGameDays;
				}
			}
			// This species is the prey.
			if (Pair.PreyTag == SpeciesTag)
			{
				const int32 PredIdx = FindSpeciesIndex(Chunk, Pair.PredatorTag);
				if (PredIdx != INDEX_NONE)
				{
					const float PredPop = CurrentPop[PredIdx];
					dX_loss -= Pair.PredationRate * PredPop * X * DeltaGameDays;
				}
			}
		}

		const float NewX = X + dX_growth + dX_death + dX_gain + dX_loss;
		NewPop[i] = FMath::Clamp(NewX, 0.f, MaxPopulationClamp);
	}

	Chunk.Population = MoveTemp(NewPop);
}
