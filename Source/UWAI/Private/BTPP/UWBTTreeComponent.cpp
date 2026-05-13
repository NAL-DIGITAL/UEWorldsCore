// Copyright NALWorlds Team. All Rights Reserved.

#include "BTPP/UWBTTreeComponent.h"
#include "BTPP/UWBTTreeAsset.h"
#include "BTPP/UWBTNode.h"
#include "BTPP/UWBTBlackboard.h"
#include "BTPP/UWBTNodeFactory.h"
#include "UWAI.h"

UUWBTTreeComponent::UUWBTTreeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	bAutoActivate = true;
}

void UUWBTTreeComponent::BeginPlay()
{
	Super::BeginPlay();

	if (TreeAsset && !Root)
	{
		InstantiateTree();
	}
	if (bAutoStart && Root)
	{
		StartTree();
	}
}

void UUWBTTreeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopTree();
	DestroyTreeInstance();
	Super::EndPlay(EndPlayReason);
}

void UUWBTTreeComponent::SetTreeAsset(UUWBTTreeAsset* InAsset)
{
	if (TreeAsset == InAsset && Root)
	{
		return;
	}
	StopTree();
	DestroyTreeInstance();
	TreeAsset = InAsset;
	if (TreeAsset)
	{
		InstantiateTree();
	}
}

void UUWBTTreeComponent::InstantiateTree()
{
	if (!TreeAsset) return;

	Blackboard = NewObject<UUWBTBlackboard>(this);
	Blackboard->ApplyEntries(TreeAsset->InitialBlackboard);

	UUWBTNodeFactory* Factory = UUWBTNodeFactory::Get();
	Root = Factory->CreateNode(TreeAsset->RootNode, this);

	if (Root)
	{
		// Recursively set owning tree on every node.
		TArray<UUWBTNode*> Stack;
		Stack.Add(Root);
		while (Stack.Num() > 0)
		{
			UUWBTNode* Node = Stack.Pop(EAllowShrinking::No);
			if (!Node) continue;
			Node->SetOwningTree(this);
			for (UUWBTNode* Child : Node->GetChildren())
			{
				Stack.Add(Child);
			}
		}
	}
	else
	{
		UE_LOG(LogUWAI, Warning,
			TEXT("UUWBTTreeComponent: failed to instantiate tree from asset '%s' (factory returned null for root class '%s')."),
			*TreeAsset->GetName(),
			*TreeAsset->RootNode.NodeClass.ToString());
	}
}

void UUWBTTreeComponent::DestroyTreeInstance()
{
	if (Root)
	{
		// OnHalt walks the tree and clears running state. After that the
		// nodes are just garbage — UE's GC will reclaim them.
		Root->OnHalt();
	}
	Root = nullptr;
	Blackboard = nullptr;
}

void UUWBTTreeComponent::AddBlackboardEntry(FName Key, const FString& Value)
{
	if (!Blackboard)
	{
		Blackboard = NewObject<UUWBTBlackboard>(this);
	}
	FUWBTBlackboardEntry Entry;
	Entry.Key = Key;
	Entry.Value = Value;
	Blackboard->ApplyEntries({Entry});
}

void UUWBTTreeComponent::StartTree()
{
	if (!Root)
	{
		if (TreeAsset)
		{
			InstantiateTree();
		}
		if (!Root)
		{
			UE_LOG(LogUWAI, Warning, TEXT("UUWBTTreeComponent::StartTree: no root, ignoring."));
			return;
		}
	}
	bRunning = true;
	bPaused = false;
}

void UUWBTTreeComponent::StopTree()
{
	if (Root && Root->GetLastStatus() == EUWBTNodeStatus::Running)
	{
		Root->OnHalt();
	}
	bRunning = false;
	bPaused = false;
}

void UUWBTTreeComponent::PauseTree()
{
	bPaused = true;
}

void UUWBTTreeComponent::ResumeTree()
{
	bPaused = false;
}

void UUWBTTreeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!IsRunning() || !Root)
	{
		return;
	}

	const EUWBTNodeStatus Status = Root->Tick(DeltaTime, Blackboard);

	if (Status == EUWBTNodeStatus::Success || Status == EUWBTNodeStatus::Failure)
	{
		++CompletedCycles;
		OnTreeCompleted.Broadcast(Status);

		if (bAutoRestart)
		{
			// Halt to clear children's internal state before next tick.
			Root->OnHalt();
		}
		else
		{
			bRunning = false;
		}
	}
}
