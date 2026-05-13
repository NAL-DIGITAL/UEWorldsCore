// Copyright NALWorlds Team. All Rights Reserved.

#include "Crowd/UWCrowdSubsystem.h"

#include "Crowd/UWCrowdComponent.h"
#include "Crowd/UWFormationComponent.h"
#include "Crowd/UWCrowdTags.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

DECLARE_STATS_GROUP(TEXT("UWCrowd"), STATGROUP_UWCrowd, STATCAT_Advanced);
DECLARE_CYCLE_STAT(TEXT("UWCrowd::Tick"), STAT_UWCrowdTick, STATGROUP_UWCrowd);
DECLARE_CYCLE_STAT(TEXT("UWCrowd::Boids"), STAT_UWCrowdBoids, STATGROUP_UWCrowd);

void UUWCrowdSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UUWCrowdSubsystem::Deinitialize()
{
	RegisteredComponents.Reset();
	RegisteredFormations.Reset();
	Super::Deinitialize();
}

bool UUWCrowdSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game
	    || WorldType == EWorldType::PIE
	    || WorldType == EWorldType::GamePreview;
}

void UUWCrowdSubsystem::Tick(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_UWCrowdTick);

	// Compact dead weak refs each tick — cheap, keeps Boids loops bounded.
	for (int32 i = RegisteredComponents.Num() - 1; i >= 0; --i)
	{
		if (!RegisteredComponents[i].IsValid())
		{
			RegisteredComponents.RemoveAtSwap(i);
		}
	}
	for (int32 i = RegisteredFormations.Num() - 1; i >= 0; --i)
	{
		if (!RegisteredFormations[i].IsValid())
		{
			RegisteredFormations.RemoveAtSwap(i);
		}
	}

	// Pull live components into a flat array, apply Boids to those without goals.
	TArray<UUWCrowdComponent*> Idle;
	Idle.Reserve(RegisteredComponents.Num());
	for (const TWeakObjectPtr<UUWCrowdComponent>& Weak : RegisteredComponents)
	{
		UUWCrowdComponent* Comp = Weak.Get();
		if (!Comp || !Comp->bIsCrowdManaged)
		{
			continue;
		}
		if (Comp->HasActiveGoal())
		{
			continue;
		}
		Idle.Add(Comp);
	}

	if (Idle.Num() >= 2)
	{
		ApplyBoidsForces(Idle, DeltaTime);
	}
}

TStatId UUWCrowdSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWCrowdSubsystem, STATGROUP_UWCrowd);
}

// ===== Registration =====

void UUWCrowdSubsystem::RegisterCrowdComponent(UUWCrowdComponent* Component)
{
	if (!Component)
	{
		return;
	}
	// Avoid duplicate entries.
	for (const TWeakObjectPtr<UUWCrowdComponent>& Weak : RegisteredComponents)
	{
		if (Weak.Get() == Component)
		{
			return;
		}
	}
	RegisteredComponents.Add(Component);
}

void UUWCrowdSubsystem::UnregisterCrowdComponent(UUWCrowdComponent* Component)
{
	if (!Component)
	{
		return;
	}
	RegisteredComponents.RemoveAll([Component](const TWeakObjectPtr<UUWCrowdComponent>& Weak)
	{
		return !Weak.IsValid() || Weak.Get() == Component;
	});
}

void UUWCrowdSubsystem::RegisterFormation(UUWFormationComponent* Formation)
{
	if (!Formation)
	{
		return;
	}
	for (const TWeakObjectPtr<UUWFormationComponent>& Weak : RegisteredFormations)
	{
		if (Weak.Get() == Formation)
		{
			return;
		}
	}
	RegisteredFormations.Add(Formation);
}

void UUWCrowdSubsystem::UnregisterFormation(UUWFormationComponent* Formation)
{
	if (!Formation)
	{
		return;
	}
	RegisteredFormations.RemoveAll([Formation](const TWeakObjectPtr<UUWFormationComponent>& Weak)
	{
		return !Weak.IsValid() || Weak.Get() == Formation;
	});
}

// ===== Queries =====

TArray<AActor*> UUWCrowdSubsystem::GetCrowdActorsInBox(const FBox& Selection) const
{
	TArray<AActor*> Out;
	Out.Reserve(RegisteredComponents.Num());

	for (const TWeakObjectPtr<UUWCrowdComponent>& Weak : RegisteredComponents)
	{
		const UUWCrowdComponent* Comp = Weak.Get();
		if (!Comp || !Comp->bIsCrowdManaged)
		{
			continue;
		}
		AActor* Actor = Comp->GetOwner();
		if (!Actor)
		{
			continue;
		}
		if (Selection.IsInside(Actor->GetActorLocation()))
		{
			Out.Add(Actor);
		}
	}
	return Out;
}

TArray<AActor*> UUWCrowdSubsystem::GetCrowdActorsInRadius(FVector Center, float Radius) const
{
	const float R2 = Radius * Radius;
	TArray<AActor*> Out;
	Out.Reserve(RegisteredComponents.Num());

	for (const TWeakObjectPtr<UUWCrowdComponent>& Weak : RegisteredComponents)
	{
		const UUWCrowdComponent* Comp = Weak.Get();
		if (!Comp || !Comp->bIsCrowdManaged)
		{
			continue;
		}
		AActor* Actor = Comp->GetOwner();
		if (!Actor)
		{
			continue;
		}
		if (FVector::DistSquared(Center, Actor->GetActorLocation()) <= R2)
		{
			Out.Add(Actor);
		}
	}
	return Out;
}

TArray<AActor*> UUWCrowdSubsystem::GetSelectedActors() const
{
	TArray<AActor*> Out;
	Out.Reserve(RegisteredComponents.Num());

	for (const TWeakObjectPtr<UUWCrowdComponent>& Weak : RegisteredComponents)
	{
		const UUWCrowdComponent* Comp = Weak.Get();
		if (!Comp || !Comp->IsSelected())
		{
			continue;
		}
		if (AActor* Actor = Comp->GetOwner())
		{
			Out.Add(Actor);
		}
	}
	return Out;
}

TArray<UUWFormationComponent*> UUWCrowdSubsystem::GetActiveFormations() const
{
	TArray<UUWFormationComponent*> Out;
	Out.Reserve(RegisteredFormations.Num());
	for (const TWeakObjectPtr<UUWFormationComponent>& Weak : RegisteredFormations)
	{
		if (UUWFormationComponent* Formation = Weak.Get())
		{
			Out.Add(Formation);
		}
	}
	return Out;
}

TArray<UUWCrowdComponent*> UUWCrowdSubsystem::CompactRegisteredComponents() const
{
	TArray<UUWCrowdComponent*> Out;
	Out.Reserve(RegisteredComponents.Num());
	for (const TWeakObjectPtr<UUWCrowdComponent>& Weak : RegisteredComponents)
	{
		if (UUWCrowdComponent* Comp = Weak.Get())
		{
			Out.Add(Comp);
		}
	}
	return Out;
}

// ===== Boids =====

void UUWCrowdSubsystem::ApplyBoidsForces(const TArray<UUWCrowdComponent*>& Components, float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_UWCrowdBoids);

	const int32 Count = Components.Num();
	if (Count < 2 || DeltaTime <= 0.f)
	{
		return;
	}

	// Cache positions & velocities to avoid repeated owner queries during O(N^2) loop.
	struct FAgent
	{
		UUWCrowdComponent* Comp = nullptr;
		FVector Location = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Radius = 100.f;
	};
	TArray<FAgent> Agents;
	Agents.Reserve(Count);
	for (UUWCrowdComponent* Comp : Components)
	{
		if (!Comp)
		{
			continue;
		}
		AActor* Owner = Comp->GetOwner();
		if (!Owner)
		{
			continue;
		}
		FAgent A;
		A.Comp = Comp;
		A.Location = Owner->GetActorLocation();
		A.Radius = Comp->AvoidanceRadius;
		if (const ACharacter* Char = Cast<ACharacter>(Owner))
		{
			if (UCharacterMovementComponent* Move = Char->GetCharacterMovement())
			{
				A.Velocity = Move->Velocity;
			}
		}
		Agents.Add(A);
	}

	const int32 N = Agents.Num();
	const float NeighborRadiusFactor = 3.f; // sample neighbors within 3x AvoidanceRadius

	for (int32 i = 0; i < N; ++i)
	{
		FAgent& Self = Agents[i];
		const float NR = Self.Radius * NeighborRadiusFactor;
		const float NR2 = NR * NR;

		FVector Separation = FVector::ZeroVector;
		FVector AvgVelocity = FVector::ZeroVector;
		FVector Centroid = FVector::ZeroVector;
		int32 NeighborCount = 0;
		int32 SeparationCount = 0;

		for (int32 j = 0; j < N; ++j)
		{
			if (i == j)
			{
				continue;
			}
			const FAgent& Other = Agents[j];
			const FVector Delta = Self.Location - Other.Location;
			const float Dist2 = Delta.SizeSquared2D();
			if (Dist2 > NR2 || Dist2 <= KINDA_SMALL_NUMBER)
			{
				continue;
			}

			NeighborCount++;
			AvgVelocity += Other.Velocity;
			Centroid    += Other.Location;

			const float MinSep = Self.Radius + Other.Radius;
			if (Dist2 < MinSep * MinSep)
			{
				// Push away with falloff proportional to inverse distance.
				const float Dist = FMath::Sqrt(Dist2);
				Separation += (Delta / FMath::Max(Dist, KINDA_SMALL_NUMBER)) * (MinSep - Dist);
				SeparationCount++;
			}
		}

		if (NeighborCount == 0)
		{
			continue;
		}

		AvgVelocity /= NeighborCount;
		Centroid    /= NeighborCount;

		const FVector Alignment = (AvgVelocity - Self.Velocity);
		const FVector Cohesion  = (Centroid - Self.Location);

		ApplyBoidsToComponent(Self.Comp, Separation, Alignment, Cohesion, DeltaTime);
	}
}

void UUWCrowdSubsystem::ApplyBoidsToComponent(UUWCrowdComponent* Component,
                                              const FVector& Separation,
                                              const FVector& Alignment,
                                              const FVector& Cohesion,
                                              float DeltaTime) const
{
	if (!Component)
	{
		return;
	}
	const AActor* Owner = Component->GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		// Boids run on the authority — clients mirror via replicated transforms.
		return;
	}

	const ACharacter* Char = Cast<ACharacter>(Owner);
	if (!Char)
	{
		return;
	}
	UCharacterMovementComponent* Move = Char->GetCharacterMovement();
	if (!Move)
	{
		return;
	}

	FVector Force = (Separation * Component->SeparationWeight)
	              + (Alignment  * Component->AlignmentWeight)
	              + (Cohesion   * Component->CohesionWeight * 0.01f); // cohesion in cm, scale down

	// Project to ground plane — vertical Boids forces tend to look bad on humanoids.
	Force.Z = 0.f;

	// Clamp magnitude to MaxSpeed so we never accelerate past locomotion cap.
	const float Mag = Force.Size();
	if (Mag > Component->MaxSpeed)
	{
		Force = Force * (Component->MaxSpeed / Mag);
	}

	FVector NewVelocity = Move->Velocity + Force * DeltaTime;
	NewVelocity.Z = Move->Velocity.Z; // preserve gravity
	const float HorizMag = NewVelocity.Size2D();
	if (HorizMag > Component->MaxSpeed)
	{
		const float Scale = Component->MaxSpeed / HorizMag;
		NewVelocity.X *= Scale;
		NewVelocity.Y *= Scale;
	}
	Move->Velocity = NewVelocity;
}

// ===== RTS commands =====

void UUWCrowdSubsystem::CommandMove(const TArray<AActor*>& Units, FVector Destination)
{
	// Naive scatter: each unit gets the same Destination. Callers that want
	// formation discipline should route through UUWFormationComponent::MoveAll.
	for (AActor* Unit : Units)
	{
		if (!Unit)
		{
			continue;
		}
		if (UUWCrowdComponent* Crowd = Unit->FindComponentByClass<UUWCrowdComponent>())
		{
			Crowd->SetCrowdGoal(Destination);
		}
	}
}

void UUWCrowdSubsystem::CommandAttack(const TArray<AActor*>& Units, AActor* Target)
{
	if (!Target)
	{
		return;
	}
	const FVector TargetLoc = Target->GetActorLocation();
	for (AActor* Unit : Units)
	{
		if (!Unit)
		{
			continue;
		}
		if (UUWCrowdComponent* Crowd = Unit->FindComponentByClass<UUWCrowdComponent>())
		{
			Crowd->SetStanceTag(UWCrowdTags::Behavior_Aggressive);
			Crowd->SetCrowdGoal(TargetLoc);
		}
	}
}

void UUWCrowdSubsystem::CommandHold(const TArray<AActor*>& Units)
{
	for (AActor* Unit : Units)
	{
		if (!Unit)
		{
			continue;
		}
		if (UUWCrowdComponent* Crowd = Unit->FindComponentByClass<UUWCrowdComponent>())
		{
			Crowd->ClearCrowdGoal();
			Crowd->SetStanceTag(UWCrowdTags::Behavior_HoldGround);
		}
	}
}
