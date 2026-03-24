// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWCropDatabase.h"

const FUWCropDefinition* UUWCropDatabase::FindCropByID(FName CropID) const
{
	for (const FUWCropDefinition& Crop : Crops)
	{
		if (Crop.CropID == CropID)
		{
			return &Crop;
		}
	}
	return nullptr;
}

bool UUWCropDatabase::FindCrop(FName CropID, FUWCropDefinition& OutCrop) const
{
	const FUWCropDefinition* Found = FindCropByID(CropID);
	if (Found)
	{
		OutCrop = *Found;
		return true;
	}
	return false;
}

TArray<FUWCropDefinition> UUWCropDatabase::GetCropsBySeason(EUWSeasonPreference Season) const
{
	TArray<FUWCropDefinition> Result;
	for (const FUWCropDefinition& Crop : Crops)
	{
		if (Crop.PreferredSeason == EUWSeasonPreference::Any || Crop.PreferredSeason == Season)
		{
			Result.Add(Crop);
		}
	}
	return Result;
}

FPrimaryAssetId UUWCropDatabase::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("CropDatabase"), GetFName());
}
