// Copyright NALWorlds Team. All Rights Reserved.

#include "PCG/UWPCGTaxonomySource.h"
#include "Core/UWContentPool.h"
#include "Core/UWContentSelector.h"
#include "PCGContext.h"
#include "Data/PCGPointData.h"
#include "Metadata/PCGMetadata.h"
#include "Metadata/PCGMetadataAccessor.h"

TArray<FPCGPinProperties> UUWPCGTaxonomySourceSettings::OutputPinProperties() const
{
	TArray<FPCGPinProperties> PinProperties;
	PinProperties.Emplace(PCGPinConstants::DefaultOutputLabel, EPCGDataType::Point);
	return PinProperties;
}

FPCGElementPtr UUWPCGTaxonomySourceSettings::CreateElement() const
{
	return MakeShared<FUWPCGTaxonomySourceElement>();
}

bool FUWPCGTaxonomySourceElement::ExecuteInternal(FPCGContext* Context) const
{
	const UUWPCGTaxonomySourceSettings* Settings = Context->GetInputSettings<UUWPCGTaxonomySourceSettings>();
	if (!Settings)
	{
		return true;
	}

	// Load the content pool
	UUWContentPool* Pool = Settings->ContentPool.LoadSynchronous();
	if (!Pool)
	{
		PCGE_LOG(Warning, GraphAndLog, FText::FromString(TEXT("UWTaxonomySource: No ContentPool assigned")));
		return true;
	}

	// Query matching entries
	TArray<FUWContentEntry> Matches = UUWContentSelector::Query(Pool, Settings->RequiredTags, Settings->ExcludeTags);

	if (Matches.Num() == 0)
	{
		PCGE_LOG(Verbose, GraphAndLog, FText::FromString(TEXT("UWTaxonomySource: No matching entries for given tags")));
		return true;
	}

	// Apply selection logic
	TArray<FUWContentEntry> Selected;
	if (Settings->bRandomSelect && Settings->MaxEntries > 0)
	{
		Selected = UUWContentSelector::SelectMultiple(Matches, Settings->MaxEntries);
	}
	else if (Settings->MaxEntries > 0)
	{
		const int32 Count = FMath::Min(Settings->MaxEntries, Matches.Num());
		Selected.Append(Matches.GetData(), Count);
	}
	else
	{
		Selected = MoveTemp(Matches);
	}

	// Create output point data
	UPCGPointData* PointData = NewObject<UPCGPointData>();
	TArray<FPCGPoint>& Points = PointData->GetMutablePoints();
	Points.Reserve(Selected.Num());

	// Create metadata attributes for taxonomy info
	UPCGMetadata* Metadata = PointData->MutableMetadata();
	FPCGMetadataAttribute<FString>* ClassPathAttr = Metadata->CreateAttribute<FString>(
		FName(TEXT("ClassPath")), FString(), true, false);
	FPCGMetadataAttribute<FString>* TagsAttr = Metadata->CreateAttribute<FString>(
		FName(TEXT("TaxonomyTags")), FString(), true, false);
	FPCGMetadataAttribute<float>* WeightAttr = Metadata->CreateAttribute<float>(
		FName(TEXT("Weight")), 1.0f, true, false);

	// Generate one point per selected entry
	FRandomStream Rng(Settings->RandomSeed);
	for (int32 i = 0; i < Selected.Num(); ++i)
	{
		const FUWContentEntry& Entry = Selected[i];

		FPCGPoint& Point = Points.Emplace_GetRef();
		Point.Transform = FTransform(FVector(i * 100.0, 0.0, 0.0)); // Default grid spacing
		Point.Density = Entry.Weight;
		Point.Seed = Rng.GetUnsignedInt();

		// Set per-point metadata
		const int64 MetadataKey = Metadata->AddEntry();
		Point.MetadataEntry = MetadataKey;

		if (ClassPathAttr)
		{
			ClassPathAttr->SetValue(MetadataKey, Entry.ClassPath);
		}
		if (TagsAttr)
		{
			TagsAttr->SetValue(MetadataKey, Entry.Tags.ToStringSimple());
		}
		if (WeightAttr)
		{
			WeightAttr->SetValue(MetadataKey, Entry.Weight);
		}
	}

	// Output the data
	TArray<FPCGTaggedData>& Outputs = Context->OutputData.TaggedData;
	FPCGTaggedData& Output = Outputs.Emplace_GetRef();
	Output.Data = PointData;
	Output.Pin = PCGPinConstants::DefaultOutputLabel;

	return true;
}
