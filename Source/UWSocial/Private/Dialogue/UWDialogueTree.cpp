// Copyright NALWorlds Team. All Rights Reserved.

#include "Dialogue/UWDialogueTree.h"
#include "Dialogue/UWDialogueSubsystem.h"
#include "UWSocial.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWDialogueTree, Log, All);

// ============================================================================
// UPrimaryDataAsset
// ============================================================================

FPrimaryAssetId UUWDialogueTree::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("UWDialogueTree"), GetFName());
}

// ============================================================================
// Node Lookup
// ============================================================================

void UUWDialogueTree::RebuildNodeCache() const
{
	NodeIndexCache.Empty(Nodes.Num());
	for (int32 i = 0; i < Nodes.Num(); ++i)
	{
		if (!Nodes[i].NodeID.IsNone())
		{
			NodeIndexCache.Add(Nodes[i].NodeID, i);
		}
	}
	bNodeCacheDirty = false;
	CachedNodeCount = Nodes.Num();
}

void UUWDialogueTree::MarkNodesChanged()
{
	bNodeCacheDirty = true;
}

const FUWDialogueNode* UUWDialogueTree::FindNode(FName NodeID) const
{
	if (NodeID.IsNone())
	{
		return nullptr;
	}

	// The cache is checked against the array it indexes rather than trusted. It used to be
	// invalidated only by PostEditChangeProperty, which is editor-only: a tree whose Nodes
	// array is filled in from C++ - exactly what a quest generator does - answered every
	// later lookup from an index built when the array was still empty or shorter.
	if (bNodeCacheDirty || CachedNodeCount != Nodes.Num())
	{
		RebuildNodeCache();
	}

	const int32* IndexPtr = NodeIndexCache.Find(NodeID);
	if (IndexPtr && Nodes.IsValidIndex(*IndexPtr))
	{
		if (Nodes[*IndexPtr].NodeID == NodeID)
		{
			return &Nodes[*IndexPtr];
		}

		// Same length, different contents: nodes were reordered or renamed in place. One
		// rebuild, one retry - if it is still not there, it genuinely is not there.
		RebuildNodeCache();
		IndexPtr = NodeIndexCache.Find(NodeID);
		if (IndexPtr && Nodes.IsValidIndex(*IndexPtr))
		{
			return &Nodes[*IndexPtr];
		}
	}

	return nullptr;
}

bool UUWDialogueTree::FindNodeByID(FName NodeID, FUWDialogueNode& OutNode) const
{
	const FUWDialogueNode* Node = FindNode(NodeID);
	if (Node)
	{
		OutNode = *Node;
		return true;
	}
	return false;
}

const FUWDialogueNode* UUWDialogueTree::FindBestEntryNode(AActor* NPCActor, AActor* PlayerActor, const TSet<FName>& DialogueFlags) const
{
	if (!NPCActor || !PlayerActor)
	{
		return nullptr;
	}

	UWorld* World = NPCActor->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	UUWDialogueSubsystem* Subsystem = World->GetSubsystem<UUWDialogueSubsystem>();
	if (!Subsystem)
	{
		return nullptr;
	}

	for (const FName& EntryID : EntryNodeIDs)
	{
		const FUWDialogueNode* Node = FindNode(EntryID);
		if (!Node)
		{
			UE_LOG(LogUWDialogueTree, Warning, TEXT("DialogueTree '%s': EntryNodeID '%s' not found in nodes"),
				*DialogueID.ToString(), *EntryID.ToString());
			continue;
		}

		if (Node->EntryConditions.Num() == 0)
		{
			// Unconditional entry node — use it
			return Node;
		}

		if (Subsystem->EvaluateConditions(Node->EntryConditions, NPCActor, PlayerActor, DialogueFlags))
		{
			return Node;
		}
	}

	return nullptr;
}

// ============================================================================
// Validation
// ============================================================================

bool UUWDialogueTree::Validate(TArray<FString>& OutErrors) const
{
	bool bValid = true;

	if (DialogueID.IsNone())
	{
		OutErrors.Add(TEXT("DialogueID is empty"));
		bValid = false;
	}

	if (EntryNodeIDs.Num() == 0)
	{
		OutErrors.Add(TEXT("No entry node IDs specified"));
		bValid = false;
	}

	if (Nodes.Num() == 0)
	{
		OutErrors.Add(TEXT("No dialogue nodes defined"));
		bValid = false;
	}

	// Check for duplicate node IDs
	TSet<FName> SeenNodeIDs;
	for (const FUWDialogueNode& Node : Nodes)
	{
		if (Node.NodeID.IsNone())
		{
			OutErrors.Add(TEXT("Node with empty NodeID found"));
			bValid = false;
			continue;
		}

		if (SeenNodeIDs.Contains(Node.NodeID))
		{
			OutErrors.Add(FString::Printf(TEXT("Duplicate NodeID: '%s'"), *Node.NodeID.ToString()));
			bValid = false;
		}
		SeenNodeIDs.Add(Node.NodeID);
	}

	// Check that entry nodes exist
	for (const FName& EntryID : EntryNodeIDs)
	{
		if (!SeenNodeIDs.Contains(EntryID))
		{
			OutErrors.Add(FString::Printf(TEXT("EntryNodeID '%s' does not exist in nodes"), *EntryID.ToString()));
			bValid = false;
		}
	}

	// Check that response targets and NextNodeIDs reference valid nodes
	for (const FUWDialogueNode& Node : Nodes)
	{
		if (Node.Responses.Num() == 0 && !Node.NextNodeID.IsNone())
		{
			if (!SeenNodeIDs.Contains(Node.NextNodeID))
			{
				OutErrors.Add(FString::Printf(TEXT("Node '%s' NextNodeID '%s' does not exist"),
					*Node.NodeID.ToString(), *Node.NextNodeID.ToString()));
				bValid = false;
			}
		}

		for (int32 i = 0; i < Node.Responses.Num(); ++i)
		{
			const FUWDialogueResponse& Response = Node.Responses[i];
			if (!Response.TargetNodeID.IsNone() && !SeenNodeIDs.Contains(Response.TargetNodeID))
			{
				OutErrors.Add(FString::Printf(TEXT("Node '%s' Response[%d] TargetNodeID '%s' does not exist"),
					*Node.NodeID.ToString(), i, *Response.TargetNodeID.ToString()));
				bValid = false;
			}
		}
	}

	return bValid;
}

// ============================================================================
// Editor
// ============================================================================

#if WITH_EDITOR
void UUWDialogueTree::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	bNodeCacheDirty = true;
}
#endif
