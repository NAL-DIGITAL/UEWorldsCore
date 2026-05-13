// Copyright NALWorlds Team. All Rights Reserved.

#include "BTPP/UWBTComposites.h"
#include "BTPP/UWBTBlackboard.h"
#include "UWAI.h"

// =============================================================================
//  Base composite
// =============================================================================
void UUWBTComposite::OnHalt()
{
	for (UUWBTNode* Child : Children)
	{
		if (Child && Child->GetLastStatus() == EUWBTNodeStatus::Running)
		{
			Child->OnHalt();
		}
	}
	ResetState();
	Super::OnHalt();
}

void UUWBTComposite::ResetState()
{
	CurrentChildIndex = 0;
}

// =============================================================================
//  Sequence
// =============================================================================
EUWBTNodeStatus UUWBTSequence::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	if (Children.Num() == 0)
	{
		return EUWBTNodeStatus::Success;
	}

	while (CurrentChildIndex < Children.Num())
	{
		UUWBTNode* Child = Children[CurrentChildIndex];
		if (!Child)
		{
			++CurrentChildIndex;
			continue;
		}

		const EUWBTNodeStatus ChildStatus = Child->Tick(DeltaTime, Blackboard);
		switch (ChildStatus)
		{
			case EUWBTNodeStatus::Running:
				return EUWBTNodeStatus::Running;
			case EUWBTNodeStatus::Failure:
				ResetState();
				return EUWBTNodeStatus::Failure;
			case EUWBTNodeStatus::Success:
				++CurrentChildIndex;
				continue;
			case EUWBTNodeStatus::Idle:
			default:
				return EUWBTNodeStatus::Running;
		}
	}

	ResetState();
	return EUWBTNodeStatus::Success;
}

// =============================================================================
//  Fallback (Selector)
// =============================================================================
EUWBTNodeStatus UUWBTFallback::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	if (Children.Num() == 0)
	{
		return EUWBTNodeStatus::Failure;
	}

	while (CurrentChildIndex < Children.Num())
	{
		UUWBTNode* Child = Children[CurrentChildIndex];
		if (!Child)
		{
			++CurrentChildIndex;
			continue;
		}

		const EUWBTNodeStatus ChildStatus = Child->Tick(DeltaTime, Blackboard);
		switch (ChildStatus)
		{
			case EUWBTNodeStatus::Running:
				return EUWBTNodeStatus::Running;
			case EUWBTNodeStatus::Success:
				ResetState();
				return EUWBTNodeStatus::Success;
			case EUWBTNodeStatus::Failure:
				++CurrentChildIndex;
				continue;
			case EUWBTNodeStatus::Idle:
			default:
				return EUWBTNodeStatus::Running;
		}
	}

	ResetState();
	return EUWBTNodeStatus::Failure;
}

// =============================================================================
//  Reactive Sequence
// =============================================================================
EUWBTNodeStatus UUWBTReactiveSequence::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	if (Children.Num() == 0)
	{
		return EUWBTNodeStatus::Success;
	}

	// Reactive: tick from index 0 every frame. If an earlier child becomes
	// Failure (or restarts back to Running), abort any later running child.
	int32 RunningIdx = INDEX_NONE;
	for (int32 i = 0; i < Children.Num(); ++i)
	{
		UUWBTNode* Child = Children[i];
		if (!Child) continue;

		const EUWBTNodeStatus ChildStatus = Child->Tick(DeltaTime, Blackboard);
		switch (ChildStatus)
		{
			case EUWBTNodeStatus::Failure:
				// Halt any later running siblings (defensive — usually none yet).
				for (int32 j = i + 1; j < Children.Num(); ++j)
				{
					if (Children[j] && Children[j]->GetLastStatus() == EUWBTNodeStatus::Running)
					{
						Children[j]->OnHalt();
					}
				}
				return EUWBTNodeStatus::Failure;

			case EUWBTNodeStatus::Running:
				RunningIdx = i;
				// Halt any later running siblings so only one is active at a time.
				for (int32 j = i + 1; j < Children.Num(); ++j)
				{
					if (Children[j] && Children[j]->GetLastStatus() == EUWBTNodeStatus::Running)
					{
						Children[j]->OnHalt();
					}
				}
				return EUWBTNodeStatus::Running;

			case EUWBTNodeStatus::Success:
				continue;

			case EUWBTNodeStatus::Idle:
			default:
				return EUWBTNodeStatus::Running;
		}
	}
	return EUWBTNodeStatus::Success;
}

// =============================================================================
//  Parallel
// =============================================================================
void UUWBTParallel::SetConfig(const FUWBTNodeConfig& Config)
{
	Super::SetConfig(Config);
	const FName PolicyName = GetParamName(TEXT("Policy"), TEXT("RequireAllSuccess"));
	if (PolicyName == TEXT("RequireOne"))
	{
		Policy = EUWBTParallelPolicy::RequireOne;
	}
	else if (PolicyName == TEXT("RequireAll"))
	{
		Policy = EUWBTParallelPolicy::RequireAll;
	}
	else
	{
		Policy = EUWBTParallelPolicy::RequireAllSuccess;
	}
}

EUWBTNodeStatus UUWBTParallel::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	if (Children.Num() == 0)
	{
		return EUWBTNodeStatus::Success;
	}

	int32 NumSuccess  = 0;
	int32 NumFailure  = 0;
	int32 NumRunning  = 0;
	const int32 NumChildren = Children.Num();

	for (UUWBTNode* Child : Children)
	{
		if (!Child) { ++NumFailure; continue; }
		const EUWBTNodeStatus S = Child->Tick(DeltaTime, Blackboard);
		switch (S)
		{
			case EUWBTNodeStatus::Success: ++NumSuccess; break;
			case EUWBTNodeStatus::Failure: ++NumFailure; break;
			case EUWBTNodeStatus::Running: ++NumRunning; break;
			default: ++NumRunning; break;
		}
	}

	auto HaltRunning = [this]()
	{
		for (UUWBTNode* Child : Children)
		{
			if (Child && Child->GetLastStatus() == EUWBTNodeStatus::Running)
			{
				Child->OnHalt();
			}
		}
	};

	switch (Policy)
	{
		case EUWBTParallelPolicy::RequireAllSuccess:
			if (NumFailure > 0) { HaltRunning(); return EUWBTNodeStatus::Failure; }
			if (NumSuccess == NumChildren) return EUWBTNodeStatus::Success;
			return EUWBTNodeStatus::Running;

		case EUWBTParallelPolicy::RequireOne:
			if (NumSuccess > 0) { HaltRunning(); return EUWBTNodeStatus::Success; }
			if (NumFailure == NumChildren) return EUWBTNodeStatus::Failure;
			return EUWBTNodeStatus::Running;

		case EUWBTParallelPolicy::RequireAll:
			if (NumRunning > 0) return EUWBTNodeStatus::Running;
			return (NumSuccess > 0) ? EUWBTNodeStatus::Success : EUWBTNodeStatus::Failure;
	}
	return EUWBTNodeStatus::Running;
}
