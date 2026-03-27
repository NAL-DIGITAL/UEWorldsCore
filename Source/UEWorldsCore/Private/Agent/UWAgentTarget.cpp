// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentTarget.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
// GAS accessed via reflection to avoid hard GameplayAbilities dependency
#include "UObject/Interface.h"
#include "Kismet/KismetMathLibrary.h"

// Forward declare to avoid hard module dependency on UWObjects
class AUWPrimitive;

// ============================================================================
// FindActorById — multi-strategy search
// ============================================================================

AActor* UUWAgentTarget::FindActorById(UWorld* World, const FString& ActorId)
{
	if (!World || ActorId.IsEmpty())
	{
		return nullptr;
	}

	// Pass 1: exact match on GetName()
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetName() == ActorId)
		{
			return *It;
		}
	}

	// Pass 2: match on ActorLabel (editor display name)
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetActorNameOrLabel() == ActorId)
		{
			return *It;
		}
	}

	// Pass 3: match on PrimitiveID (for UWPrimitive subclasses)
	// Use reflection to avoid hard dependency on UWPrimitive module
	static FName PrimitiveIDPropName(TEXT("PrimitiveID"));
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		FProperty* Prop = Actor->GetClass()->FindPropertyByName(PrimitiveIDPropName);
		if (Prop)
		{
			FName PrimID;
			const FNameProperty* NameProp = CastField<FNameProperty>(Prop);
			if (NameProp)
			{
				PrimID = NameProp->GetPropertyValue_InContainer(Actor);
				if (PrimID.ToString() == ActorId)
				{
					return Actor;
				}
			}
		}
	}

	// Pass 4: substring match as fallback (case-insensitive)
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		FString ActorName = Actor->GetName();
		if (ActorName.Contains(ActorId, ESearchCase::IgnoreCase))
		{
			return Actor;
		}
		FString Label = Actor->GetActorNameOrLabel();
		if (Label.Contains(ActorId, ESearchCase::IgnoreCase))
		{
			return Actor;
		}
	}

	return nullptr;
}

// ============================================================================
// Resolve — actor_id param -> specific actor, empty -> player pawn
// ============================================================================

AActor* UUWAgentTarget::Resolve(UWorld* World, const FString& ActorId)
{
	if (!World)
	{
		return nullptr;
	}

	if (ActorId.IsEmpty())
	{
		// Default: local player pawn
		APlayerController* PC = World->GetFirstPlayerController();
		return PC ? PC->GetPawn() : nullptr;
	}

	return FindActorById(World, ActorId);
}

// ============================================================================
// ResolveCharacter — resolve and cast to ACharacter
// ============================================================================

ACharacter* UUWAgentTarget::ResolveCharacter(UWorld* World, const FString& ActorId)
{
	return Cast<ACharacter>(Resolve(World, ActorId));
}

// ============================================================================
// ResolveController — get the PlayerController driving the target
// ============================================================================

APlayerController* UUWAgentTarget::ResolveController(UWorld* World, const FString& ActorId)
{
	if (!World)
	{
		return nullptr;
	}

	if (ActorId.IsEmpty())
	{
		return World->GetFirstPlayerController();
	}

	AActor* Actor = FindActorById(World, ActorId);
	if (!Actor)
	{
		return nullptr;
	}

	// If it's a pawn, get its controller
	APawn* Pawn = Cast<APawn>(Actor);
	if (Pawn)
	{
		return Cast<APlayerController>(Pawn->GetController());
	}

	return nullptr;
}

// ============================================================================
// GetASC — get AbilitySystemComponent via IAbilitySystemInterface
// ============================================================================

UActorComponent* UUWAgentTarget::GetASC(AActor* Actor)
{
	if (!Actor) return nullptr;

	// Try IAbilitySystemInterface via reflection
	UFunction* GetASCFunc = Actor->FindFunction(FName("GetAbilitySystemComponent"));
	if (GetASCFunc)
	{
		struct { UObject* ReturnValue; } Parms;
		Parms.ReturnValue = nullptr;
		Actor->ProcessEvent(GetASCFunc, &Parms);
		return Cast<UActorComponent>(Parms.ReturnValue);
	}

	// Fallback: search components by class name
	static UClass* ASCClass = FindObject<UClass>(nullptr, TEXT("/Script/GameplayAbilities.AbilitySystemComponent"));
	if (ASCClass)
	{
		for (UActorComponent* Comp : Actor->GetComponents())
		{
			if (Comp && Comp->IsA(ASCClass)) return Comp;
		}
	}

	return nullptr;
}

// ============================================================================
// GetDistance — distance between two actors
// ============================================================================

float UUWAgentTarget::GetDistance(AActor* A, AActor* B)
{
	if (!A || !B)
	{
		return MAX_FLT;
	}
	return FVector::Dist(A->GetActorLocation(), B->GetActorLocation());
}

// ============================================================================
// IsAlive — check if the actor is alive via multiple strategies
// ============================================================================

bool UUWAgentTarget::IsAlive(AActor* Actor)
{
	if (!Actor || !IsValid(Actor))
	{
		return false;
	}

	// Strategy 1: Call IsAlive UFUNCTION via reflection (works for UWCharacter)
	UFunction* IsAliveFunc = Actor->FindFunction(FName("IsAlive"));
	if (IsAliveFunc)
	{
		struct { bool ReturnValue; } Parms;
		Parms.ReturnValue = true;
		Actor->ProcessEvent(IsAliveFunc, &Parms);
		return Parms.ReturnValue;
	}

	// Strategy 2: Check GAS Health via reflection on ASC component
	UActorComponent* ASC = GetASC(Actor);
	if (ASC)
	{
		// GAS attribute access is complex via reflection; skip to metric-based check
	}

	// Strategy 3: Check for a GetMetricValue UFUNCTION (UWCharacter metrics system)
	UFunction* MetricFunc = Actor->FindFunction(FName("GetMetricValue"));
	if (MetricFunc)
	{
		struct { FName MetricName; float ReturnValue; } Parms;
		Parms.MetricName = FName("Health");
		Parms.ReturnValue = -1.f;
		Actor->ProcessEvent(MetricFunc, &Parms);
		if (Parms.ReturnValue >= 0.f)
		{
			return Parms.ReturnValue > 0.f;
		}
	}

	// Strategy 4: If the actor is a Pawn, check if it has a controller (alive pawns typically do)
	APawn* Pawn = Cast<APawn>(Actor);
	if (Pawn)
	{
		return Pawn->GetController() != nullptr;
	}

	// Fallback: if we can't determine, assume alive unless pending kill
	return true;
}

// ============================================================================
// IsInRange — check if source actor is within range of target
// ============================================================================

bool UUWAgentTarget::IsInRange(AActor* Source, AActor* Target, float Range)
{
	return GetDistance(Source, Target) <= Range;
}

// ============================================================================
// GetForward — get actor's forward direction vector
// ============================================================================

FVector UUWAgentTarget::GetForward(AActor* Actor)
{
	if (!Actor)
	{
		return FVector::ForwardVector;
	}
	return Actor->GetActorForwardVector();
}

// ============================================================================
// LookAt — rotate actor to face a target location
// ============================================================================

void UUWAgentTarget::LookAt(AActor* Actor, const FVector& Target)
{
	if (!Actor)
	{
		return;
	}

	FVector ActorLoc = Actor->GetActorLocation();
	FVector Direction = (Target - ActorLoc).GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		return;
	}

	FRotator LookRotation = Direction.Rotation();

	// If this is a pawn with a controller, use the controller to set rotation
	APawn* Pawn = Cast<APawn>(Actor);
	if (Pawn)
	{
		AController* Controller = Pawn->GetController();
		if (Controller)
		{
			Controller->SetControlRotation(LookRotation);
			return;
		}
	}

	// Otherwise set actor rotation directly (keep current pitch/roll)
	FRotator CurrentRot = Actor->GetActorRotation();
	CurrentRot.Yaw = LookRotation.Yaw;
	Actor->SetActorRotation(CurrentRot);
}
