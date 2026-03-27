// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWFishDatabase.h"
#include "UWObjects.h"

bool UUWFishDatabase::SelectRandomFish(FRandomStream& RNG, FName CurrentBait, FName TimeOfDay, FName Weather, FUWFishEntry& OutFish) const
{
	// Build filtered candidate list with cumulative weights
	TArray<const FUWFishEntry*> Candidates;
	float TotalWeight = 0.0f;

	for (const FUWFishEntry& Entry : Fish)
	{
		if (MatchesConditions(Entry, CurrentBait, TimeOfDay, Weather))
		{
			Candidates.Add(&Entry);
			TotalWeight += Entry.Weight;
		}
	}

	if (Candidates.Num() == 0 || TotalWeight <= 0.0f)
	{
		return false;
	}

	// Weighted random selection
	float Roll = RNG.FRandRange(0.0f, TotalWeight);
	float Accumulated = 0.0f;

	for (const FUWFishEntry* Candidate : Candidates)
	{
		Accumulated += Candidate->Weight;
		if (Roll <= Accumulated)
		{
			OutFish = *Candidate;
			return true;
		}
	}

	// Floating-point edge case — return last candidate
	OutFish = *Candidates.Last();
	return true;
}

TArray<FUWFishEntry> UUWFishDatabase::GetAvailableFish(FName Bait, FName TimeOfDay, FName Weather) const
{
	TArray<FUWFishEntry> Result;
	for (const FUWFishEntry& Entry : Fish)
	{
		if (MatchesConditions(Entry, Bait, TimeOfDay, Weather))
		{
			Result.Add(Entry);
		}
	}
	return Result;
}

bool UUWFishDatabase::FindFish(FName FishID, FUWFishEntry& OutFish) const
{
	const FUWFishEntry* Found = FindFishByID(FishID);
	if (Found)
	{
		OutFish = *Found;
		return true;
	}
	return false;
}

const FUWFishEntry* UUWFishDatabase::FindFishByID(FName FishID) const
{
	for (const FUWFishEntry& Entry : Fish)
	{
		if (Entry.FishID == FishID)
		{
			return &Entry;
		}
	}
	return nullptr;
}

FPrimaryAssetId UUWFishDatabase::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("FishDatabase"), GetFName());
}

bool UUWFishDatabase::MatchesConditions(const FUWFishEntry& Entry, FName Bait, FName TimeOfDay, FName Weather)
{
	// Bait check: if fish requires specific bait, player must have it
	if (!Entry.RequiredBait.IsNone() && Entry.RequiredBait != Bait)
	{
		return false;
	}

	// Time of day check
	if (!Entry.RequiredTimeOfDay.IsNone() && !TimeOfDay.IsNone() && Entry.RequiredTimeOfDay != TimeOfDay)
	{
		return false;
	}

	// Weather check
	if (!Entry.RequiredWeather.IsNone() && !Weather.IsNone() && Entry.RequiredWeather != Weather)
	{
		return false;
	}

	return true;
}
