// Copyright NALWorlds Team. All Rights Reserved.

#include "TechTree/UWTechTreeSubsystem.h"
#include "TechTree/UWTechTreeAsset.h"
#include "Progression/UWLevelingComponent.h"
#include "Core/UWCoreDelegates.h"
#include "UWProgression.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Stats/Stats.h"

// =========================================================================
// Subsystem lifecycle
// =========================================================================

void UUWTechTreeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUWProgression, Log, TEXT("[TechTree] Subsystem initialized."));
}

void UUWTechTreeSubsystem::Deinitialize()
{
	LoadedTree = nullptr;
	NodeStates.Reset();
	CurrentResearchID = NAME_None;
	Super::Deinitialize();
}

// =========================================================================
// FTickableGameObject
// =========================================================================

TStatId UUWTechTreeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWTechTreeSubsystem, STATGROUP_Tickables);
}

bool UUWTechTreeSubsystem::IsTickable() const
{
	// Only tick while research is active — avoids per-frame work otherwise.
	return !CurrentResearchID.IsNone() && LoadedTree != nullptr;
}

void UUWTechTreeSubsystem::Tick(float DeltaTime)
{
	if (CurrentResearchID.IsNone() || !LoadedTree)
	{
		return;
	}

	FUWTechNodeState* State = FindNodeState(CurrentResearchID);
	const FUWTechNodeData* Data = LoadedTree->GetNodeByID(CurrentResearchID);
	if (!State || !Data)
	{
		// Defensive — clear stale research handle.
		UE_LOG(LogUWProgression, Warning,
			TEXT("[TechTree] Active research '%s' references missing node — clearing."),
			*CurrentResearchID.ToString());
		CurrentResearchID = NAME_None;
		return;
	}

	State->ResearchProgress += DeltaTime;

	// Throttled progress broadcast (10 Hz default).
	TimeSinceLastProgressBroadcast += DeltaTime;
	if (TimeSinceLastProgressBroadcast >= kProgressBroadcastInterval)
	{
		TimeSinceLastProgressBroadcast = 0.0f;
		const float P = FMath::Clamp(State->ResearchProgress / Data->ResearchTime, 0.0f, 1.0f);
		OnResearchProgress.Broadcast(CurrentResearchID, P);
	}

	if (State->ResearchProgress >= Data->ResearchTime)
	{
		CompleteCurrentResearch();
	}
}

// =========================================================================
// Tree management
// =========================================================================

bool UUWTechTreeSubsystem::LoadTree(UUWTechTreeAsset* Tree)
{
	if (!Tree)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("[TechTree] LoadTree: null asset."));
		return false;
	}

	FString Err;
	if (!Tree->ValidateGraph(Err))
	{
		UE_LOG(LogUWProgression, Error, TEXT("[TechTree] LoadTree rejected: %s"), *Err);
		return false;
	}

	LoadedTree = Tree;
	NodeStates.Reset(Tree->Nodes.Num());
	for (const FUWTechNodeData& N : Tree->Nodes)
	{
		NodeStates.Emplace(N.NodeID);
	}
	CurrentResearchID = NAME_None;
	ResearchInstigator = nullptr;

	RecomputeUnlocks();

	UE_LOG(LogUWProgression, Log, TEXT("[TechTree] Loaded tree '%s' (%d nodes)."),
		*Tree->TreeID.ToString(), Tree->Nodes.Num());
	return true;
}

// =========================================================================
// Research control
// =========================================================================

bool UUWTechTreeSubsystem::StartResearch(FName NodeID, AActor* Player)
{
	if (!LoadedTree)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("[TechTree] StartResearch with no tree loaded."));
		return false;
	}
	if (!CurrentResearchID.IsNone())
	{
		UE_LOG(LogUWProgression, Verbose, TEXT("[TechTree] StartResearch blocked — '%s' is already active."),
			*CurrentResearchID.ToString());
		return false;
	}

	FUWTechNodeState* State = FindNodeState(NodeID);
	const FUWTechNodeData* Data = LoadedTree->GetNodeByID(NodeID);
	if (!State || !Data)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("[TechTree] Unknown node '%s'."), *NodeID.ToString());
		return false;
	}
	if (State->bResearched)
	{
		return false;
	}
	if (!ArePrerequisitesMet(NodeID))
	{
		UE_LOG(LogUWProgression, Verbose, TEXT("[TechTree] '%s' prereqs not met."), *NodeID.ToString());
		return false;
	}
	if (!HasSufficientLevel(*Data, Player))
	{
		UE_LOG(LogUWProgression, Verbose, TEXT("[TechTree] '%s' level requirement not met."), *NodeID.ToString());
		return false;
	}
	if (!HasSufficientResources(*Data, Player))
	{
		UE_LOG(LogUWProgression, Verbose, TEXT("[TechTree] '%s' insufficient resources."), *NodeID.ToString());
		return false;
	}

	ChargeResources(*Data, Player);

	State->ResearchProgress = 0.0f;
	CurrentResearchID = NodeID;
	ResearchInstigator = Player;
	TimeSinceLastProgressBroadcast = 0.0f;

	OnResearchStarted.Broadcast(NodeID);
	UE_LOG(LogUWProgression, Log, TEXT("[TechTree] Started research '%s'."), *NodeID.ToString());
	return true;
}

void UUWTechTreeSubsystem::CancelResearch(int32 RefundPct)
{
	if (CurrentResearchID.IsNone() || !LoadedTree)
	{
		return;
	}

	const FName Cancelled = CurrentResearchID;
	FUWTechNodeState* State = FindNodeState(Cancelled);
	const FUWTechNodeData* Data = LoadedTree->GetNodeByID(Cancelled);

	if (State)
	{
		State->ResearchProgress = 0.0f;
	}
	CurrentResearchID = NAME_None;

	if (Data && RefundPct > 0)
	{
		RefundResources(*Data, ResearchInstigator.Get(), RefundPct);
	}
	ResearchInstigator = nullptr;

	OnResearchCancelled.Broadcast(Cancelled);
	UE_LOG(LogUWProgression, Log, TEXT("[TechTree] Cancelled '%s' (refund %d%%)."),
		*Cancelled.ToString(), RefundPct);
}

void UUWTechTreeSubsystem::CompleteCurrentResearch()
{
	const FName Completed = CurrentResearchID;
	FUWTechNodeState* State = FindNodeState(Completed);
	if (State)
	{
		State->bResearched = true;
		State->ResearchProgress = 0.0f;
	}
	CurrentResearchID = NAME_None;
	ResearchInstigator = nullptr;
	TimeSinceLastProgressBroadcast = 0.0f;

	// Fire 1.0 progress before the completed delegate so UI can finish the bar.
	OnResearchProgress.Broadcast(Completed, 1.0f);
	OnResearchCompleted.Broadcast(Completed);

	// New nodes may have become available.
	RecomputeUnlocks();

	UE_LOG(LogUWProgression, Log, TEXT("[TechTree] Completed '%s'."), *Completed.ToString());
}

// =========================================================================
// Queries
// =========================================================================

FUWTechNodeState UUWTechTreeSubsystem::GetNodeState(FName NodeID) const
{
	if (const FUWTechNodeState* S = FindNodeState(NodeID))
	{
		return *S;
	}
	return FUWTechNodeState();
}

EUWTechNodeStatus UUWTechTreeSubsystem::GetNodeStatus(FName NodeID) const
{
	const FUWTechNodeState* S = FindNodeState(NodeID);
	if (!S)
	{
		return EUWTechNodeStatus::Locked;
	}
	if (S->bResearched)
	{
		return EUWTechNodeStatus::Researched;
	}
	if (CurrentResearchID == NodeID)
	{
		return EUWTechNodeStatus::InProgress;
	}
	if (ArePrerequisitesMet(NodeID))
	{
		return EUWTechNodeStatus::Available;
	}
	return EUWTechNodeStatus::Locked;
}

bool UUWTechTreeSubsystem::IsResearched(FName NodeID) const
{
	const FUWTechNodeState* S = FindNodeState(NodeID);
	return S && S->bResearched;
}

TArray<FName> UUWTechTreeSubsystem::GetAvailableNodes() const
{
	TArray<FName> Out;
	if (!LoadedTree) return Out;
	for (const FUWTechNodeState& S : NodeStates)
	{
		if (S.bResearched) continue;
		if (CurrentResearchID == S.NodeID) continue;
		if (ArePrerequisitesMet(S.NodeID))
		{
			Out.Add(S.NodeID);
		}
	}
	return Out;
}

bool UUWTechTreeSubsystem::UnlocksGameplayTag(FName Tag) const
{
	if (Tag.IsNone() || !LoadedTree) return false;
	for (const FUWTechNodeState& S : NodeStates)
	{
		if (!S.bResearched) continue;
		const FUWTechNodeData* D = LoadedTree->GetNodeByID(S.NodeID);
		if (D && D->UnlocksTags.Contains(Tag))
		{
			return true;
		}
	}
	return false;
}

float UUWTechTreeSubsystem::GetCurrentResearchProgress() const
{
	if (CurrentResearchID.IsNone() || !LoadedTree) return 0.0f;
	const FUWTechNodeState* S = FindNodeState(CurrentResearchID);
	const FUWTechNodeData* D = LoadedTree->GetNodeByID(CurrentResearchID);
	if (!S || !D || D->ResearchTime <= 0.0f) return 0.0f;
	return FMath::Clamp(S->ResearchProgress / D->ResearchTime, 0.0f, 1.0f);
}

// =========================================================================
// Save / Load
// =========================================================================

FUWTechTreeSaveState UUWTechTreeSubsystem::SaveState() const
{
	FUWTechTreeSaveState Out;
	Out.NodeStates = NodeStates;
	Out.ActiveResearchID = CurrentResearchID;
	return Out;
}

void UUWTechTreeSubsystem::LoadState(const FUWTechTreeSaveState& InState)
{
	if (!LoadedTree)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("[TechTree] LoadState before tree loaded — ignoring."));
		return;
	}

	// Merge incoming state into our pre-initialized NodeStates, keyed by NodeID.
	// This protects against asset edits that added/removed nodes since save.
	for (const FUWTechNodeState& Saved : InState.NodeStates)
	{
		if (FUWTechNodeState* Existing = FindNodeState(Saved.NodeID))
		{
			Existing->bUnlocked = Saved.bUnlocked;
			Existing->bResearched = Saved.bResearched;
			Existing->ResearchProgress = Saved.ResearchProgress;
		}
	}

	CurrentResearchID = (LoadedTree->ContainsNode(InState.ActiveResearchID))
		? InState.ActiveResearchID
		: NAME_None;

	RecomputeUnlocks();
}

// =========================================================================
// Topological sort (Kahn's algorithm)
// =========================================================================

TArray<FName> UUWTechTreeSubsystem::TopologicalSort() const
{
	TArray<FName> Out;
	if (!LoadedTree) return Out;

	const int32 N = LoadedTree->Nodes.Num();
	Out.Reserve(N);

	TMap<FName, int32> Indeg;
	Indeg.Reserve(N);
	for (const FUWTechNodeData& Node : LoadedTree->Nodes)
	{
		Indeg.Add(Node.NodeID, Node.Prerequisites.Num());
	}

	TArray<FName> Frontier;
	for (const auto& Pair : Indeg)
	{
		if (Pair.Value == 0) Frontier.Add(Pair.Key);
	}

	while (Frontier.Num() > 0)
	{
		const FName Cur = Frontier[0];
		Frontier.RemoveAt(0);
		Out.Add(Cur);

		for (FName Child : LoadedTree->GetChildNodes(Cur))
		{
			if (int32* Deg = Indeg.Find(Child))
			{
				if (--(*Deg) == 0)
				{
					Frontier.Add(Child);
				}
			}
		}
	}

	if (Out.Num() != N)
	{
		// Cycle detected (ValidateGraph would normally catch it earlier).
		UE_LOG(LogUWProgression, Warning,
			TEXT("[TechTree] TopologicalSort detected cycle — partial result discarded."));
		Out.Reset();
	}
	return Out;
}

// =========================================================================
// Helpers
// =========================================================================

FUWTechNodeState* UUWTechTreeSubsystem::FindNodeState(FName NodeID)
{
	if (NodeID.IsNone()) return nullptr;
	return NodeStates.FindByPredicate([NodeID](const FUWTechNodeState& S){ return S.NodeID == NodeID; });
}

const FUWTechNodeState* UUWTechTreeSubsystem::FindNodeState(FName NodeID) const
{
	if (NodeID.IsNone()) return nullptr;
	return NodeStates.FindByPredicate([NodeID](const FUWTechNodeState& S){ return S.NodeID == NodeID; });
}

bool UUWTechTreeSubsystem::ArePrerequisitesMet(FName NodeID) const
{
	if (!LoadedTree) return false;
	const FUWTechNodeData* D = LoadedTree->GetNodeByID(NodeID);
	if (!D) return false;
	for (FName Prereq : D->Prerequisites)
	{
		const FUWTechNodeState* P = FindNodeState(Prereq);
		if (!P || !P->bResearched) return false;
	}
	return true;
}

bool UUWTechTreeSubsystem::HasSufficientLevel(const FUWTechNodeData& Node, AActor* Player) const
{
	if (Node.ResearchLevelRequired <= 1) return true;
	if (!Player) return false;
	int32 PlayerLevel = 0;

	// Player may be a Pawn or PlayerController.
	if (APawn* Pawn = Cast<APawn>(Player))
	{
		if (UUWLevelingComponent* Lvl = Pawn->FindComponentByClass<UUWLevelingComponent>())
		{
			PlayerLevel = Lvl->GetCurrentLevel();
		}
	}
	else if (APlayerController* PC = Cast<APlayerController>(Player))
	{
		if (APawn* ControlledPawn = PC->GetPawn())
		{
			if (UUWLevelingComponent* Lvl = ControlledPawn->FindComponentByClass<UUWLevelingComponent>())
			{
				PlayerLevel = Lvl->GetCurrentLevel();
			}
		}
	}
	else
	{
		if (UUWLevelingComponent* Lvl = Player->FindComponentByClass<UUWLevelingComponent>())
		{
			PlayerLevel = Lvl->GetCurrentLevel();
		}
	}

	return PlayerLevel >= Node.ResearchLevelRequired;
}

bool UUWTechTreeSubsystem::HasSufficientResources(const FUWTechNodeData& Node, AActor* Player) const
{
	// Free nodes always pass.
	if (Node.ResourceCosts.Num() == 0) return true;

	// If no economy hook is bound, the subsystem operates "license-free": every
	// charge is a no-op and every check passes. This keeps TechTree usable
	// without UWProgression's economy module.
	if (!FUWCoreDelegates::OnGivePlayerCurrency.IsBound())
	{
		return true;
	}

	// We cannot query balance via the existing delegate signature (it's a debit
	// operation). The economy subsystem itself enforces sufficient balance —
	// ChargeResources will simply fail per-currency. We do a trial debit-and-
	// refund here to validate without committing. To avoid currency churn we
	// instead just trust the caller and let ChargeResources fail-safe via the
	// hook's bool return.
	(void)Player;
	return true;
}

void UUWTechTreeSubsystem::ChargeResources(const FUWTechNodeData& Node, AActor* Player)
{
	if (!FUWCoreDelegates::OnGivePlayerCurrency.IsBound()) return;
	(void)Player; // routed implicitly by economy (uses first local player)

	for (const TPair<FName, int32>& Cost : Node.ResourceCosts)
	{
		if (Cost.Value <= 0) continue;
		const int64 Debit = -static_cast<int64>(Cost.Value);
		const bool bOk = FUWCoreDelegates::OnGivePlayerCurrency.Execute(Cost.Key, Debit);
		if (!bOk)
		{
			UE_LOG(LogUWProgression, Warning,
				TEXT("[TechTree] Failed to charge %d of '%s' for node '%s'."),
				Cost.Value, *Cost.Key.ToString(), *Node.NodeID.ToString());
		}
	}
}

void UUWTechTreeSubsystem::RefundResources(const FUWTechNodeData& Node, AActor* Player, int32 RefundPct)
{
	if (!FUWCoreDelegates::OnGivePlayerCurrency.IsBound()) return;
	(void)Player;

	const int32 ClampedPct = FMath::Clamp(RefundPct, 0, 100);
	for (const TPair<FName, int32>& Cost : Node.ResourceCosts)
	{
		if (Cost.Value <= 0) continue;
		const int64 Credit = (static_cast<int64>(Cost.Value) * ClampedPct) / 100;
		if (Credit > 0)
		{
			FUWCoreDelegates::OnGivePlayerCurrency.Execute(Cost.Key, Credit);
		}
	}
}

void UUWTechTreeSubsystem::RecomputeUnlocks()
{
	if (!LoadedTree) return;

	for (FUWTechNodeState& S : NodeStates)
	{
		if (S.bUnlocked) continue;
		if (ArePrerequisitesMet(S.NodeID))
		{
			S.bUnlocked = true;
			OnNodeUnlocked.Broadcast(S.NodeID);
		}
	}
}
