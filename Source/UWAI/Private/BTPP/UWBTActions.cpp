// Copyright NALWorlds Team. All Rights Reserved.

#include "BTPP/UWBTActions.h"
#include "BTPP/UWBTBlackboard.h"
#include "BTPP/UWBTTreeComponent.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "UWAI.h"

// =============================================================================
//  MoveTo
// =============================================================================
void UUWBTMoveToAction::SetConfig(const FUWBTNodeConfig& Config)
{
	Super::SetConfig(Config);
	TargetKey         = GetParamName(TEXT("TargetKey"), TargetKey);
	ActorKey          = GetParamName(TEXT("ActorKey"), ActorKey);
	AcceptanceRadius  = GetParamFloat(TEXT("AcceptanceRadius"), AcceptanceRadius);
	bUsePathfinding   = GetParamBool(TEXT("bUsePathfinding"), bUsePathfinding);
}

APawn* UUWBTMoveToAction::ResolveControlledPawn() const
{
	if (!OwningTree.IsValid()) return nullptr;
	AActor* Owner = OwningTree->GetOwner();
	if (!Owner) return nullptr;
	if (APawn* AsPawn = Cast<APawn>(Owner)) return AsPawn;
	if (AAIController* Ctrl = Cast<AAIController>(Owner))
	{
		return Ctrl->GetPawn();
	}
	return nullptr;
}

AAIController* UUWBTMoveToAction::ResolveAIController() const
{
	APawn* Pawn = ResolveControlledPawn();
	if (!Pawn) return nullptr;
	return Cast<AAIController>(Pawn->GetController());
}

void UUWBTMoveToAction::OnHalt()
{
	if (bRequestIssued)
	{
		if (AAIController* Ctrl = ResolveAIController())
		{
			Ctrl->StopMovement();
		}
		bRequestIssued = false;
		ActiveRequestID = INDEX_NONE;
	}
	Super::OnHalt();
}

EUWBTNodeStatus UUWBTMoveToAction::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	AAIController* Ctrl = ResolveAIController();
	if (!Ctrl)
	{
		UE_LOG(LogUWAI, VeryVerbose, TEXT("BTPP MoveTo: no AIController on owner."));
		return EUWBTNodeStatus::Failure;
	}

	// Resolve destination — actor takes precedence over location.
	AActor* TargetActor = Blackboard ? Blackboard->GetActor(ActorKey) : nullptr;
	FVector TargetLoc = FVector::ZeroVector;
	bool bHasLoc = Blackboard ? Blackboard->GetVector(TargetKey, TargetLoc) : false;

	if (!TargetActor && !bHasLoc)
	{
		return EUWBTNodeStatus::Failure;
	}

	if (!bRequestIssued)
	{
		FAIMoveRequest Req;
		Req.SetAcceptanceRadius(AcceptanceRadius);
		Req.SetUsePathfinding(bUsePathfinding);
		Req.SetAllowPartialPath(true);
		if (TargetActor)
		{
			Req.SetGoalActor(TargetActor);
		}
		else
		{
			Req.SetGoalLocation(TargetLoc);
		}

		const FPathFollowingRequestResult Result = Ctrl->MoveTo(Req);
		bRequestIssued = true;
		ActiveRequestID = static_cast<int32>(Result.MoveId.GetID());

		if (Result.Code == EPathFollowingRequestResult::Failed)
		{
			bRequestIssued = false;
			return EUWBTNodeStatus::Failure;
		}
		if (Result.Code == EPathFollowingRequestResult::AlreadyAtGoal)
		{
			bRequestIssued = false;
			return EUWBTNodeStatus::Success;
		}
		return EUWBTNodeStatus::Running;
	}

	// Already moving — poll path-following.
	UPathFollowingComponent* PFC = Ctrl->GetPathFollowingComponent();
	if (!PFC)
	{
		bRequestIssued = false;
		return EUWBTNodeStatus::Failure;
	}

	const EPathFollowingStatus::Type Status = PFC->GetStatus();
	if (Status == EPathFollowingStatus::Idle)
	{
		// Movement ended (success or aborted). Treat reach-by-distance as success.
		const FVector Pawn = Ctrl->GetPawn() ? Ctrl->GetPawn()->GetActorLocation() : FVector::ZeroVector;
		const FVector Goal = TargetActor ? TargetActor->GetActorLocation() : TargetLoc;
		const float Dist = FVector::Dist(Pawn, Goal);
		bRequestIssued = false;
		return (Dist <= AcceptanceRadius + 1.f) ? EUWBTNodeStatus::Success : EUWBTNodeStatus::Failure;
	}

	return EUWBTNodeStatus::Running;
}

// =============================================================================
//  PlayAnim
// =============================================================================
void UUWBTPlayAnimAction::SetConfig(const FUWBTNodeConfig& Config)
{
	Super::SetConfig(Config);
	FString MontageStr;
	if (GetParam(TEXT("Montage"), MontageStr))
	{
		MontagePath = FSoftObjectPath(MontageStr);
	}
	PlayRate    = GetParamFloat(TEXT("PlayRate"), PlayRate);
	bWaitFinish = GetParamBool(TEXT("bWaitFinish"), bWaitFinish);
	Elapsed = 0.f;
	Duration = 0.f;
}

void UUWBTPlayAnimAction::OnHalt()
{
	if (OwningTree.IsValid())
	{
		if (ACharacter* Char = Cast<ACharacter>(OwningTree->GetOwner()))
		{
			if (USkeletalMeshComponent* Mesh = Char->GetMesh())
			{
				if (UAnimInstance* Anim = Mesh->GetAnimInstance())
				{
					if (CachedMontage.IsValid() && Anim->Montage_IsPlaying(CachedMontage.Get()))
					{
						Anim->Montage_Stop(0.1f, CachedMontage.Get());
					}
				}
			}
		}
	}
	Elapsed = 0.f;
	Duration = 0.f;
	Super::OnHalt();
}

EUWBTNodeStatus UUWBTPlayAnimAction::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	if (!OwningTree.IsValid()) return EUWBTNodeStatus::Failure;

	ACharacter* Char = Cast<ACharacter>(OwningTree->GetOwner());
	if (!Char)
	{
		// Try via AIController
		if (AAIController* Ctrl = Cast<AAIController>(OwningTree->GetOwner()))
		{
			Char = Cast<ACharacter>(Ctrl->GetPawn());
		}
	}
	if (!Char) return EUWBTNodeStatus::Failure;

	USkeletalMeshComponent* Mesh = Char->GetMesh();
	UAnimInstance* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
	if (!Anim) return EUWBTNodeStatus::Failure;

	if (LastStatus != EUWBTNodeStatus::Running)
	{
		// Start
		if (!CachedMontage.IsValid())
		{
			UObject* Loaded = MontagePath.TryLoad();
			CachedMontage = Cast<UAnimMontage>(Loaded);
		}
		if (!CachedMontage.IsValid())
		{
			UE_LOG(LogUWAI, Warning, TEXT("BTPP PlayAnim: failed to load montage '%s'"), *MontagePath.ToString());
			return EUWBTNodeStatus::Failure;
		}
		Duration = Anim->Montage_Play(CachedMontage.Get(), PlayRate);
		Elapsed = 0.f;
		if (Duration <= 0.f) return EUWBTNodeStatus::Failure;
		if (!bWaitFinish) return EUWBTNodeStatus::Success;
		return EUWBTNodeStatus::Running;
	}

	Elapsed += DeltaTime;
	if (!CachedMontage.IsValid() || !Anim->Montage_IsPlaying(CachedMontage.Get()))
	{
		return EUWBTNodeStatus::Success;
	}
	if (Duration > 0.f && Elapsed >= Duration)
	{
		return EUWBTNodeStatus::Success;
	}
	return EUWBTNodeStatus::Running;
}

// =============================================================================
//  SetBlackboardValue
// =============================================================================
void UUWBTSetBlackboardValueAction::SetConfig(const FUWBTNodeConfig& Config)
{
	Super::SetConfig(Config);
	Key = GetParamName(TEXT("Key"), Key);
	FString V;
	if (GetParam(TEXT("Value"), V)) { Value = V; }
}

EUWBTNodeStatus UUWBTSetBlackboardValueAction::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	if (!Blackboard || Key.IsNone()) return EUWBTNodeStatus::Failure;

	if (Value.StartsWith(TEXT("f:")))
	{
		Blackboard->SetFloat(Key, FCString::Atof(*Value.Mid(2)));
	}
	else if (Value.StartsWith(TEXT("i:")))
	{
		Blackboard->SetInt(Key, FCString::Atoi(*Value.Mid(2)));
	}
	else if (Value.StartsWith(TEXT("b:")))
	{
		const FString Rest = Value.Mid(2);
		Blackboard->SetBool(Key, Rest == TEXT("1") || Rest.Equals(TEXT("true"), ESearchCase::IgnoreCase));
	}
	else if (Value.StartsWith(TEXT("v:")))
	{
		TArray<FString> Parts;
		Value.Mid(2).ParseIntoArray(Parts, TEXT(","), true);
		if (Parts.Num() == 3)
		{
			Blackboard->SetVector(Key,
				FVector(FCString::Atof(*Parts[0]),
						FCString::Atof(*Parts[1]),
						FCString::Atof(*Parts[2])));
		}
		else
		{
			Blackboard->SetString(Key, Value);
		}
	}
	else
	{
		Blackboard->SetString(Key, Value);
	}
	return EUWBTNodeStatus::Success;
}

// =============================================================================
//  Wait
// =============================================================================
void UUWBTWaitAction::SetConfig(const FUWBTNodeConfig& Config)
{
	Super::SetConfig(Config);
	WaitTime = GetParamFloat(TEXT("WaitTime"), WaitTime);
	Elapsed = 0.f;
}

void UUWBTWaitAction::OnHalt()
{
	Elapsed = 0.f;
	Super::OnHalt();
}

EUWBTNodeStatus UUWBTWaitAction::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	if (LastStatus != EUWBTNodeStatus::Running)
	{
		Elapsed = 0.f;
	}
	Elapsed += DeltaTime;
	if (Elapsed >= WaitTime)
	{
		Elapsed = 0.f;
		return EUWBTNodeStatus::Success;
	}
	return EUWBTNodeStatus::Running;
}

// =============================================================================
//  Log
// =============================================================================
void UUWBTLogAction::SetConfig(const FUWBTNodeConfig& Config)
{
	Super::SetConfig(Config);
	FString V;
	if (GetParam(TEXT("Message"), V)) { Message = V; }
	Verbosity = GetParamName(TEXT("Verbosity"), Verbosity);
}

EUWBTNodeStatus UUWBTLogAction::ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard)
{
	if (Verbosity == TEXT("Error"))
	{
		UE_LOG(LogUWAI, Error, TEXT("[BTPP] %s"), *Message);
	}
	else if (Verbosity == TEXT("Warning"))
	{
		UE_LOG(LogUWAI, Warning, TEXT("[BTPP] %s"), *Message);
	}
	else
	{
		UE_LOG(LogUWAI, Log, TEXT("[BTPP] %s"), *Message);
	}
	return EUWBTNodeStatus::Success;
}
