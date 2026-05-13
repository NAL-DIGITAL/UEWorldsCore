// Copyright NALWorlds Team. All Rights Reserved.

#include "BTPP/UWBTNode.h"
#include "BTPP/UWBTBlackboard.h"
#include "BTPP/UWBTNodeFactory.h"
#include "BTPP/UWBTTreeComponent.h"
#include "UWAI.h"

UUWBTNode::UUWBTNode()
{
}

void UUWBTNode::SetOwningTree(UUWBTTreeComponent* InOwner)
{
	OwningTree = InOwner;
}

EUWBTNodeStatus UUWBTNode::Tick(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	const bool bWasIdle = LastStatus == EUWBTNodeStatus::Idle || LastStatus == EUWBTNodeStatus::Success || LastStatus == EUWBTNodeStatus::Failure;
	if (bWasIdle)
	{
		OnEnter(Blackboard);
	}

	const EUWBTNodeStatus NewStatus = ExecuteTick(DeltaTime, Blackboard);

	if (NewStatus == EUWBTNodeStatus::Success || NewStatus == EUWBTNodeStatus::Failure)
	{
		OnExit(NewStatus, Blackboard);
	}

	LastStatus = NewStatus;
	return NewStatus;
}

EUWBTNodeStatus UUWBTNode::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	// Base no-op: leaves immediately succeed. Subclasses must override.
	return EUWBTNodeStatus::Success;
}

void UUWBTNode::OnHalt()
{
	for (UUWBTNode* Child : Children)
	{
		if (Child && Child->LastStatus == EUWBTNodeStatus::Running)
		{
			Child->OnHalt();
		}
	}
	LastStatus = EUWBTNodeStatus::Idle;
}

void UUWBTNode::SetConfig(const FUWBTNodeConfig& Config)
{
	NodeID    = Config.NodeID.IsNone() ? *FString::Printf(TEXT("Node_%s"), *Config.NodeClass.ToString()) : Config.NodeID;
	NodeClass = Config.NodeClass;
	Params    = Config.Params;

	// Children instantiation is performed by the factory so it has access
	// to the registry; this method only stores leaf data. Factory is the
	// single owner of recursive construction.
}

bool UUWBTNode::GetParam(FName Key, FString& OutValue) const
{
	for (const FUWBTBlackboardEntry& Entry : Params)
	{
		if (Entry.Key == Key)
		{
			OutValue = Entry.Value;
			return true;
		}
	}
	return false;
}

float UUWBTNode::GetParamFloat(FName Key, float Default) const
{
	FString V;
	if (GetParam(Key, V))
	{
		return FCString::Atof(*V);
	}
	return Default;
}

int32 UUWBTNode::GetParamInt(FName Key, int32 Default) const
{
	FString V;
	if (GetParam(Key, V))
	{
		return FCString::Atoi(*V);
	}
	return Default;
}

bool UUWBTNode::GetParamBool(FName Key, bool Default) const
{
	FString V;
	if (GetParam(Key, V))
	{
		return V == TEXT("1") || V.Equals(TEXT("true"), ESearchCase::IgnoreCase) || V.Equals(TEXT("yes"), ESearchCase::IgnoreCase);
	}
	return Default;
}

FName UUWBTNode::GetParamName(FName Key, FName Default) const
{
	FString V;
	if (GetParam(Key, V) && !V.IsEmpty())
	{
		return FName(*V);
	}
	return Default;
}
