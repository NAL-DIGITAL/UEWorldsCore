// Copyright NALWorlds Team. All Rights Reserved.

#include "TechTree/UWTechTreeAsset.h"
#include "UWProgression.h"

const FUWTechNodeData* UUWTechTreeAsset::GetNodeByID(FName NodeID) const
{
	if (NodeID.IsNone())
	{
		return nullptr;
	}
	return Nodes.FindByPredicate([NodeID](const FUWTechNodeData& N)
	{
		return N.NodeID == NodeID;
	});
}

FUWTechNodeData UUWTechTreeAsset::FindNodeByID(FName NodeID, bool& bOutFound) const
{
	if (const FUWTechNodeData* Found = GetNodeByID(NodeID))
	{
		bOutFound = true;
		return *Found;
	}
	bOutFound = false;
	return FUWTechNodeData();
}

TArray<FName> UUWTechTreeAsset::GetChildNodes(FName ParentID) const
{
	TArray<FName> Out;
	if (ParentID.IsNone())
	{
		return Out;
	}
	for (const FUWTechNodeData& N : Nodes)
	{
		if (N.Prerequisites.Contains(ParentID))
		{
			Out.Add(N.NodeID);
		}
	}
	return Out;
}

bool UUWTechTreeAsset::ContainsNode(FName NodeID) const
{
	return GetNodeByID(NodeID) != nullptr;
}

TArray<FName> UUWTechTreeAsset::GetAllNodeIDs() const
{
	TArray<FName> Out;
	Out.Reserve(Nodes.Num());
	for (const FUWTechNodeData& N : Nodes)
	{
		Out.Add(N.NodeID);
	}
	return Out;
}

bool UUWTechTreeAsset::ValidateGraph(FString& OutError) const
{
	OutError.Reset();

	// 1. Build id-set; detect duplicate / empty ids.
	TSet<FName> Seen;
	Seen.Reserve(Nodes.Num());
	for (const FUWTechNodeData& N : Nodes)
	{
		if (N.NodeID.IsNone())
		{
			OutError = FString::Printf(TEXT("TechTree '%s': node with empty NodeID"), *TreeID.ToString());
			return false;
		}
		bool bAlreadyIn = false;
		Seen.Add(N.NodeID, &bAlreadyIn);
		if (bAlreadyIn)
		{
			OutError = FString::Printf(TEXT("TechTree '%s': duplicate NodeID '%s'"),
				*TreeID.ToString(), *N.NodeID.ToString());
			return false;
		}
	}

	// 2. Verify every prereq exists; ResearchTime > 0.
	for (const FUWTechNodeData& N : Nodes)
	{
		if (N.ResearchTime <= 0.0f)
		{
			OutError = FString::Printf(TEXT("TechTree '%s': node '%s' has non-positive ResearchTime"),
				*TreeID.ToString(), *N.NodeID.ToString());
			return false;
		}
		for (FName Prereq : N.Prerequisites)
		{
			if (!Seen.Contains(Prereq))
			{
				OutError = FString::Printf(
					TEXT("TechTree '%s': node '%s' has missing prerequisite '%s'"),
					*TreeID.ToString(), *N.NodeID.ToString(), *Prereq.ToString());
				return false;
			}
			if (Prereq == N.NodeID)
			{
				OutError = FString::Printf(TEXT("TechTree '%s': node '%s' is its own prerequisite"),
					*TreeID.ToString(), *N.NodeID.ToString());
				return false;
			}
		}
	}

	// 3. Iterative DFS cycle detection.
	//    Color: 0 = white (unvisited), 1 = gray (on stack), 2 = black (done).
	TMap<FName, uint8> Color;
	Color.Reserve(Nodes.Num());
	for (const FUWTechNodeData& N : Nodes)
	{
		Color.Add(N.NodeID, 0);
	}

	struct FFrame
	{
		FName ID;
		int32 PrereqIndex;
	};

	for (const FUWTechNodeData& Root : Nodes)
	{
		if (Color[Root.NodeID] != 0) continue;

		TArray<FFrame> Stack;
		Stack.Push({ Root.NodeID, 0 });
		Color[Root.NodeID] = 1;

		while (Stack.Num() > 0)
		{
			FFrame& Top = Stack.Last();
			const FUWTechNodeData* TopNode = GetNodeByID(Top.ID);
			check(TopNode);

			if (Top.PrereqIndex < TopNode->Prerequisites.Num())
			{
				const FName Next = TopNode->Prerequisites[Top.PrereqIndex++];
				const uint8 C = Color.FindRef(Next);
				if (C == 1)
				{
					// Edge to a gray node = back edge = cycle.
					OutError = FString::Printf(
						TEXT("TechTree '%s': cycle detected involving node '%s' → '%s'"),
						*TreeID.ToString(), *Top.ID.ToString(), *Next.ToString());
					return false;
				}
				if (C == 0)
				{
					Color[Next] = 1;
					Stack.Push({ Next, 0 });
				}
				// black → already fully explored, skip
			}
			else
			{
				Color[Top.ID] = 2;
				Stack.Pop(EAllowShrinking::No);
			}
		}
	}

	return true;
}

FPrimaryAssetId UUWTechTreeAsset::GetPrimaryAssetId() const
{
	const FName AssetType("UWTechTree");
	const FName AssetName = TreeID.IsNone() ? GetFName() : TreeID;
	return FPrimaryAssetId(AssetType, AssetName);
}

void UUWTechTreeAsset::ValidateAndLog() const
{
	FString Err;
	if (!ValidateGraph(Err))
	{
		UE_LOG(LogUWProgression, Warning, TEXT("[TechTree] Validation failed: %s"), *Err);
	}
}

#if WITH_EDITOR
void UUWTechTreeAsset::PostLoad()
{
	Super::PostLoad();
	ValidateAndLog();
}

void UUWTechTreeAsset::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	ValidateAndLog();
}
#endif
