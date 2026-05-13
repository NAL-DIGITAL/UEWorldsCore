// Copyright NALWorlds Team. All Rights Reserved.

#include "BTPP/UWBTDecorators.h"
#include "BTPP/UWBTBlackboard.h"
#include "BTPP/UWBTTreeComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UWAI.h"

// =============================================================================
//  Decorator base
// =============================================================================
void UUWBTDecorator::OnHalt()
{
	if (UUWBTNode* Child = GetChild())
	{
		if (Child->GetLastStatus() == EUWBTNodeStatus::Running)
		{
			Child->OnHalt();
		}
	}
	Super::OnHalt();
}

UUWBTNode* UUWBTDecorator::GetChild() const
{
	if (Children.Num() == 0) return nullptr;
	if (Children.Num() > 1)
	{
		UE_LOG(LogUWAI, Warning,
			TEXT("BTPP Decorator '%s' has %d children but only the first is used."),
			*NodeID.ToString(), Children.Num());
	}
	return Children[0];
}

// =============================================================================
//  Inverter
// =============================================================================
EUWBTNodeStatus UUWBTInverter::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	UUWBTNode* Child = GetChild();
	if (!Child) return EUWBTNodeStatus::Failure;

	const EUWBTNodeStatus S = Child->Tick(DeltaTime, Blackboard);
	switch (S)
	{
		case EUWBTNodeStatus::Success: return EUWBTNodeStatus::Failure;
		case EUWBTNodeStatus::Failure: return EUWBTNodeStatus::Success;
		default: return S;
	}
}

// =============================================================================
//  Repeater
// =============================================================================
void UUWBTRepeater::SetConfig(const FUWBTNodeConfig& Config)
{
	Super::SetConfig(Config);
	Count = GetParamInt(TEXT("Count"), 1);
	Mode  = GetParamName(TEXT("Mode"), TEXT("Count"));
	CompletedCycles = 0;
}

EUWBTNodeStatus UUWBTRepeater::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	UUWBTNode* Child = GetChild();
	if (!Child) return EUWBTNodeStatus::Failure;

	const EUWBTNodeStatus S = Child->Tick(DeltaTime, Blackboard);

	if (Mode == TEXT("UntilSuccess"))
	{
		if (S == EUWBTNodeStatus::Success) return EUWBTNodeStatus::Success;
		// Failure or Running → keep going (Failure re-arms child next tick via OnEnter cycle).
		return EUWBTNodeStatus::Running;
	}

	if (Mode == TEXT("UntilFailure"))
	{
		if (S == EUWBTNodeStatus::Failure) return EUWBTNodeStatus::Success;
		return EUWBTNodeStatus::Running;
	}

	// Default: "Count"
	if (S == EUWBTNodeStatus::Running)
	{
		return EUWBTNodeStatus::Running;
	}
	if (S == EUWBTNodeStatus::Success || S == EUWBTNodeStatus::Failure)
	{
		++CompletedCycles;
		if (Count > 0 && CompletedCycles >= Count)
		{
			CompletedCycles = 0;
			return EUWBTNodeStatus::Success;
		}
		return EUWBTNodeStatus::Running;
	}
	return EUWBTNodeStatus::Running;
}

// =============================================================================
//  Timeout
// =============================================================================
void UUWBTTimeoutDecorator::SetConfig(const FUWBTNodeConfig& Config)
{
	Super::SetConfig(Config);
	TimeoutSeconds = GetParamFloat(TEXT("Timeout"), TimeoutSeconds);
	Elapsed = 0.f;
}

void UUWBTTimeoutDecorator::OnHalt()
{
	Elapsed = 0.f;
	Super::OnHalt();
}

EUWBTNodeStatus UUWBTTimeoutDecorator::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	UUWBTNode* Child = GetChild();
	if (!Child) return EUWBTNodeStatus::Failure;

	if (LastStatus != EUWBTNodeStatus::Running)
	{
		Elapsed = 0.f;
	}

	Elapsed += DeltaTime;
	if (TimeoutSeconds > 0.f && Elapsed >= TimeoutSeconds)
	{
		if (Child->GetLastStatus() == EUWBTNodeStatus::Running)
		{
			Child->OnHalt();
		}
		Elapsed = 0.f;
		return EUWBTNodeStatus::Failure;
	}

	const EUWBTNodeStatus S = Child->Tick(DeltaTime, Blackboard);
	if (S == EUWBTNodeStatus::Success || S == EUWBTNodeStatus::Failure)
	{
		Elapsed = 0.f;
	}
	return S;
}

// =============================================================================
//  Cooldown
// =============================================================================
void UUWBTCooldownDecorator::SetConfig(const FUWBTNodeConfig& Config)
{
	Super::SetConfig(Config);
	CooldownSeconds = GetParamFloat(TEXT("Cooldown"), CooldownSeconds);
	NextAvailableTime = 0.f;
}

EUWBTNodeStatus UUWBTCooldownDecorator::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	UUWBTNode* Child = GetChild();
	if (!Child) return EUWBTNodeStatus::Failure;

	const UWorld* World = OwningTree.IsValid() && OwningTree->GetOwner()
		? OwningTree->GetOwner()->GetWorld()
		: GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.f;

	// Gate
	if (Now < NextAvailableTime && Child->GetLastStatus() != EUWBTNodeStatus::Running)
	{
		return EUWBTNodeStatus::Failure;
	}

	const EUWBTNodeStatus S = Child->Tick(DeltaTime, Blackboard);
	if (S == EUWBTNodeStatus::Success || S == EUWBTNodeStatus::Failure)
	{
		NextAvailableTime = Now + FMath::Max(0.f, CooldownSeconds);
	}
	return S;
}

// =============================================================================
//  Blackboard Condition
// =============================================================================
void UUWBTBlackboardConditionDecorator::SetConfig(const FUWBTNodeConfig& Config)
{
	Super::SetConfig(Config);
	Key   = GetParamName(TEXT("Key"), Key);
	Op    = GetParamName(TEXT("Op"), Op);
	FString V;
	if (GetParam(TEXT("Value"), V)) { Value = V; }
}

EUWBTNodeStatus UUWBTBlackboardConditionDecorator::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	if (!Blackboard)
	{
		return EUWBTNodeStatus::Failure;
	}

	bool bGate = false;

	if (Op == TEXT("Exists"))
	{
		bGate = Blackboard->HasKey(Key);
	}
	else if (Op == TEXT("NotExists"))
	{
		bGate = !Blackboard->HasKey(Key);
	}
	else if (Op == TEXT("Equals") || Op == TEXT("NotEquals"))
	{
		FString Current;
		const bool bFound = Blackboard->GetString(Key, Current);
		const bool bEq = bFound && Current.Equals(Value, ESearchCase::CaseSensitive);
		bGate = (Op == TEXT("Equals")) ? bEq : !bEq;
	}
	else if (Op == TEXT("Greater") || Op == TEXT("Less"))
	{
		float Current = 0.f;
		const bool bFound = Blackboard->GetFloat(Key, Current);
		if (bFound)
		{
			const float Threshold = FCString::Atof(*Value);
			bGate = (Op == TEXT("Greater")) ? (Current > Threshold) : (Current < Threshold);
		}
	}
	else
	{
		UE_LOG(LogUWAI, Warning, TEXT("BTPP BBCondition: unknown Op '%s'"), *Op.ToString());
		return EUWBTNodeStatus::Failure;
	}

	if (!bGate)
	{
		return EUWBTNodeStatus::Failure;
	}

	UUWBTNode* Child = GetChild();
	if (!Child) return EUWBTNodeStatus::Success;
	return Child->Tick(DeltaTime, Blackboard);
}
