// Copyright NALWorlds Team. All Rights Reserved.

#include "TechTree/UWTechTreeUIComponent.h"
#include "TechTree/UWTechTreeAsset.h"
#include "TechTree/UWTechTreeSubsystem.h"
#include "UWProgression.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

UUWTechTreeUIComponent::UUWTechTreeUIComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UUWTechTreeSubsystem* UUWTechTreeUIComponent::GetSubsystem() const
{
	const UWorld* World = GetWorld();
	if (!World) return nullptr;
	if (UGameInstance* GI = World->GetGameInstance())
	{
		return GI->GetSubsystem<UUWTechTreeSubsystem>();
	}
	return nullptr;
}

void UUWTechTreeUIComponent::BuildDepthMap(const UUWTechTreeAsset& Tree, TMap<FName, int32>& OutDepth) const
{
	OutDepth.Reset();
	OutDepth.Reserve(Tree.Nodes.Num());

	// Initialise all to -1 (unknown).
	for (const FUWTechNodeData& N : Tree.Nodes)
	{
		OutDepth.Add(N.NodeID, -1);
	}

	// Iterative pass: assign depth = max(depth(prereqs)) + 1. Repeat until no
	// changes. Since the graph is guaranteed acyclic (ValidateGraph), this
	// converges in at most O(V) passes; in practice 2-3.
	bool bChanged = true;
	int32 Iterations = 0;
	const int32 MaxIterations = Tree.Nodes.Num() + 1;
	while (bChanged && Iterations++ < MaxIterations)
	{
		bChanged = false;
		for (const FUWTechNodeData& N : Tree.Nodes)
		{
			int32 NewDepth;
			if (N.Prerequisites.Num() == 0)
			{
				NewDepth = 0;
			}
			else
			{
				int32 MaxPrereq = -1;
				bool bAllResolved = true;
				for (FName Prereq : N.Prerequisites)
				{
					const int32* PD = OutDepth.Find(Prereq);
					if (!PD || *PD < 0)
					{
						bAllResolved = false;
						break;
					}
					MaxPrereq = FMath::Max(MaxPrereq, *PD);
				}
				if (!bAllResolved) continue;
				NewDepth = MaxPrereq + 1;
			}

			int32& Existing = OutDepth.FindChecked(N.NodeID);
			if (Existing != NewDepth)
			{
				Existing = NewDepth;
				bChanged = true;
			}
		}
	}
}

TMap<FName, FVector2D> UUWTechTreeUIComponent::CalculateNodeLayout() const
{
	TMap<FName, FVector2D> Out;
	UUWTechTreeSubsystem* Sub = GetSubsystem();
	if (!Sub) return Out;
	UUWTechTreeAsset* Tree = Sub->GetLoadedTree();
	if (!Tree) return Out;

	TMap<FName, int32> Depths;
	BuildDepthMap(*Tree, Depths);

	// Group node IDs by depth in tree-authoring order.
	TMap<int32, TArray<FName>> ByDepth;
	for (const FUWTechNodeData& N : Tree->Nodes)
	{
		const int32 D = Depths.FindRef(N.NodeID);
		if (D < 0) continue; // shouldn't happen on a valid DAG
		ByDepth.FindOrAdd(D).Add(N.NodeID);
	}

	// Centre each row horizontally so the tree visually balances.
	for (auto& Pair : ByDepth)
	{
		const int32 Depth = Pair.Key;
		const TArray<FName>& Row = Pair.Value;
		const float RowWidth = (Row.Num() - 1) * HorizontalSpacing;
		const float StartX = Origin.X - RowWidth * 0.5f;
		const float Y = Origin.Y + Depth * VerticalSpacing;
		for (int32 i = 0; i < Row.Num(); ++i)
		{
			Out.Add(Row[i], FVector2D(StartX + i * HorizontalSpacing, Y));
		}
	}
	return Out;
}

FLinearColor UUWTechTreeUIComponent::GetNodeColorByStatus(EUWTechNodeStatus Status) const
{
	switch (Status)
	{
		case EUWTechNodeStatus::Researched:  return ColorResearched;
		case EUWTechNodeStatus::InProgress:  return ColorInProgress;
		case EUWTechNodeStatus::Available:   return ColorAvailable;
		case EUWTechNodeStatus::Locked:
		default:                             return ColorLocked;
	}
}

int32 UUWTechTreeUIComponent::GetNodeDepth(FName NodeID) const
{
	UUWTechTreeSubsystem* Sub = GetSubsystem();
	if (!Sub) return -1;
	UUWTechTreeAsset* Tree = Sub->GetLoadedTree();
	if (!Tree) return -1;

	TMap<FName, int32> Depths;
	BuildDepthMap(*Tree, Depths);
	const int32* D = Depths.Find(NodeID);
	return D ? *D : -1;
}
