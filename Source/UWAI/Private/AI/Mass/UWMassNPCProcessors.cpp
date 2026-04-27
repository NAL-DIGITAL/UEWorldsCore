// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Mass/UWMassNPCProcessors.h"
#include "AI/Mass/UWMassNPCFragments.h"
#include "AI/UWNPCGroupSubsystem.h"
#include "MassCommonFragments.h"
#include "MassCommonTypes.h"
#include "MassExecutionContext.h"
#include "MassMovementFragments.h"
#include "MassLODTypes.h"
#include "MassRepresentationTypes.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

// ─── LOD Processor ───────────────────────────────────────────────

UUWMassLODProcessor::UUWMassLODProcessor()
{
	ExecutionOrder.ExecuteInGroup = UE::Mass::ProcessorGroupNames::LOD;
	ProcessingPhase = EMassProcessingPhase::PrePhysics;
	bRequiresGameThreadExecution = false;
}

void UUWMassLODProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.Initialize(EntityManager);
	EntityQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FUWMassLODFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.RegisterWithProcessor(*this);
}

void UUWMassLODProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	// Gather player locations
	TArray<FVector> PlayerLocations;
	if (const UWorld* World = EntityManager.GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (const APlayerController* PC = It->Get())
			{
				if (const APawn* Pawn = PC->GetPawn())
				{
					PlayerLocations.Add(Pawn->GetActorLocation());
				}
			}
		}
	}

	if (PlayerLocations.IsEmpty())
	{
		return;
	}

	const float DeltaTime = Context.GetDeltaTimeSeconds();

	EntityQuery.ForEachEntityChunk(Context, [this, &PlayerLocations, DeltaTime](FMassExecutionContext& ChunkContext)
	{
		const int32 NumEntities = ChunkContext.GetNumEntities();
		const auto TransformList = ChunkContext.GetFragmentView<FTransformFragment>();
		auto LODList = ChunkContext.GetMutableFragmentView<FUWMassLODFragment>();

		for (int32 i = 0; i < NumEntities; ++i)
		{
			const FVector EntityLocation = TransformList[i].GetTransform().GetLocation();
			float MinDist = MAX_FLT;
			for (const FVector& PlayerLoc : PlayerLocations)
			{
				MinDist = FMath::Min(MinDist, FVector::Dist(EntityLocation, PlayerLoc));
			}

			FUWMassLODFragment& LOD = LODList[i];
			LOD.DistanceToNearestPlayer = MinDist;

			// Update promotion timer
			if (MinDist <= ActorPromotionDistance && LOD.LayerState == EUWNPCLayerState::Mass)
			{
				LOD.PromotionTimer += DeltaTime;
				if (LOD.PromotionTimer >= PromotionTimeRequired)
				{
					LOD.LayerState = EUWNPCLayerState::PendingPromotion;
				}
			}
			else if (MinDist > MassDemotionDistance && LOD.LayerState == EUWNPCLayerState::Mass)
			{
				// Too far — demote to Ghost (handled by LayerBridge)
				LOD.LayerState = EUWNPCLayerState::Ghost;
			}
			else
			{
				LOD.PromotionTimer = 0.0f;
			}
		}
	});
}

// ─── Steering Processor ──────────────────────────────────────────

UUWMassSteeringProcessor::UUWMassSteeringProcessor()
{
	ExecutionOrder.ExecuteInGroup = UE::Mass::ProcessorGroupNames::Movement;
	ProcessingPhase = EMassProcessingPhase::PrePhysics;
	bRequiresGameThreadExecution = false;
}

void UUWMassSteeringProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.Initialize(EntityManager);
	EntityQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FUWMassSteeringFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FUWMassNPCFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FMassVelocityFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.RegisterWithProcessor(*this);
}

void UUWMassSteeringProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	const float DeltaTime = Context.GetDeltaTimeSeconds();

	EntityQuery.ForEachEntityChunk(Context, [DeltaTime](FMassExecutionContext& ChunkContext)
	{
		const int32 NumEntities = ChunkContext.GetNumEntities();
		auto TransformList = ChunkContext.GetMutableFragmentView<FTransformFragment>();
		auto SteeringList = ChunkContext.GetMutableFragmentView<FUWMassSteeringFragment>();
		const auto NPCList = ChunkContext.GetFragmentView<FUWMassNPCFragment>();
		auto VelocityList = ChunkContext.GetMutableFragmentView<FMassVelocityFragment>();

		for (int32 i = 0; i < NumEntities; ++i)
		{
			FUWMassSteeringFragment& Steering = SteeringList[i];
			FMassVelocityFragment& Velocity = VelocityList[i];

			// Clamp steering force
			FVector Force = Steering.CurrentForce;
			const float ForceMag = Force.Size();
			if (ForceMag > Steering.MaxForce)
			{
				Force = Force.GetSafeNormal() * Steering.MaxForce;
			}

			// Apply force as acceleration
			FVector NewVelocity = Velocity.Value + Force * DeltaTime;

			// Clamp to max speed
			const float Speed = NewVelocity.Size();
			if (Speed > Steering.MaxSpeed)
			{
				NewVelocity = NewVelocity.GetSafeNormal() * Steering.MaxSpeed;
			}

			Velocity.Value = NewVelocity;

			// Update transform
			FTransform& Transform = TransformList[i].GetMutableTransform();
			Transform.SetLocation(Transform.GetLocation() + Velocity.Value * DeltaTime);

			// Face movement direction
			if (Speed > 10.0f)
			{
				Transform.SetRotation(NewVelocity.GetSafeNormal().ToOrientationQuat());
			}

			// Decay force (applied forces are one-shot from other processors)
			Steering.CurrentForce = FVector::ZeroVector;
		}
	});
}

// ─── Flock Processor ─────────────────────────────────────────────

UUWMassFlockProcessor::UUWMassFlockProcessor()
{
	ExecutionOrder.ExecuteInGroup = UE::Mass::ProcessorGroupNames::Movement;
	ExecutionOrder.ExecuteBefore.Add(TEXT("UUWMassSteeringProcessor"));
	ProcessingPhase = EMassProcessingPhase::PrePhysics;
	bRequiresGameThreadExecution = false;
}

void UUWMassFlockProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.Initialize(EntityManager);
	EntityQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FUWMassFlockFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FUWMassSteeringFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.RegisterWithProcessor(*this);

	SpatialHash.Initialize(NeighborRadius);
}

void UUWMassFlockProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	// Phase 1: Rebuild spatial hash
	SpatialHash.Clear();

	EntityQuery.ForEachEntityChunk(Context, [this](FMassExecutionContext& ChunkContext)
	{
		const int32 NumEntities = ChunkContext.GetNumEntities();
		const auto TransformList = ChunkContext.GetFragmentView<FTransformFragment>();

		for (int32 i = 0; i < NumEntities; ++i)
		{
			SpatialHash.Insert(
				ChunkContext.GetEntity(i),
				TransformList[i].GetTransform().GetLocation()
			);
		}
	});

	if (SpatialHash.Num() < 2)
	{
		return;
	}

	// Phase 2: Calculate Boids forces
	// We need a snapshot of transforms for consistent neighbor queries
	// Since the spatial hash has locations, we query it in the second pass.

	EntityQuery.ForEachEntityChunk(Context, [this](FMassExecutionContext& ChunkContext)
	{
		const int32 NumEntities = ChunkContext.GetNumEntities();
		const auto TransformList = ChunkContext.GetFragmentView<FTransformFragment>();
		const auto FlockList = ChunkContext.GetFragmentView<FUWMassFlockFragment>();
		auto SteeringList = ChunkContext.GetMutableFragmentView<FUWMassSteeringFragment>();

		for (int32 i = 0; i < NumEntities; ++i)
		{
			const FVector MyLocation = TransformList[i].GetTransform().GetLocation();
			const FUWMassFlockFragment& Flock = FlockList[i];
			const FMassEntityHandle MyHandle = ChunkContext.GetEntity(i);

			// Query all neighbors with their locations for full Boids computation
			TArray<TPair<FMassEntityHandle, FVector>> NeighborsWithLoc;
			SpatialHash.QueryNeighborsWithLocations(MyLocation, NeighborRadius, NeighborsWithLoc);

			if (NeighborsWithLoc.Num() <= 1)
			{
				continue;
			}

			FVector Separation = FVector::ZeroVector;
			FVector Alignment = FVector::ZeroVector;
			FVector CohesionCenter = FVector::ZeroVector;
			int32 NeighborCount = 0;

			for (const auto& [NHandle, NLocation] : NeighborsWithLoc)
			{
				if (NHandle == MyHandle)
				{
					continue;
				}

				++NeighborCount;

				// Cohesion: accumulate neighbor positions for center-of-mass
				CohesionCenter += NLocation;

				// Alignment: accumulate neighbor velocities (approximated by direction from us)
				// In a full impl we'd read FMassVelocityFragment; use position delta as proxy
				const FVector ToNeighbor = NLocation - MyLocation;
				Alignment += ToNeighbor.GetSafeNormal();
			}

			// Separation: steer away from very close neighbors (tighter radius)
			TArray<TPair<FMassEntityHandle, FVector>> SepNeighbors;
			SpatialHash.QueryNeighborsWithLocations(MyLocation, SeparationRadius, SepNeighbors);

			for (const auto& [NHandle, NLocation] : SepNeighbors)
			{
				if (NHandle == MyHandle)
				{
					continue;
				}
				const FVector Away = MyLocation - NLocation;
				const float DistSq = Away.SizeSquared();
				if (DistSq > SMALL_NUMBER)
				{
					// Weight inversely by distance — closer neighbors push harder
					Separation += Away.GetSafeNormal() / FMath::Sqrt(DistSq);
				}
			}

			// Finalize Cohesion and Alignment
			FVector CohesionForce = FVector::ZeroVector;
			if (NeighborCount > 0)
			{
				CohesionCenter /= static_cast<float>(NeighborCount);
				CohesionForce = (CohesionCenter - MyLocation).GetSafeNormal();
				Alignment = Alignment.GetSafeNormal();
			}

			// Apply Boids force to steering
			SteeringList[i].CurrentForce +=
				Separation * Flock.SeparationWeight +
				Alignment * Flock.AlignmentWeight +
				CohesionForce * Flock.CohesionWeight;
		}
	});
}

// ─── Group Processor ─────────────────────────────────────────────

UUWMassGroupProcessor::UUWMassGroupProcessor()
{
	ExecutionOrder.ExecuteInGroup = UE::Mass::ProcessorGroupNames::Movement;
	ExecutionOrder.ExecuteBefore.Add(TEXT("UUWMassSteeringProcessor"));
	ProcessingPhase = EMassProcessingPhase::PrePhysics;
	bRequiresGameThreadExecution = true;  // accesses subsystem
}

void UUWMassGroupProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.Initialize(EntityManager);
	EntityQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FUWMassGroupFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FUWMassSteeringFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FUWMassNPCFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.RegisterWithProcessor(*this);
}

void UUWMassGroupProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	const UWorld* World = EntityManager.GetWorld();
	if (!World)
	{
		return;
	}

	UUWNPCGroupSubsystem* GroupSys = World->GetSubsystem<UUWNPCGroupSubsystem>();
	if (!GroupSys)
	{
		return;
	}

	EntityQuery.ForEachEntityChunk(Context, [GroupSys](FMassExecutionContext& ChunkContext)
	{
		const int32 NumEntities = ChunkContext.GetNumEntities();
		const auto TransformList = ChunkContext.GetFragmentView<FTransformFragment>();
		const auto GroupList = ChunkContext.GetFragmentView<FUWMassGroupFragment>();
		auto SteeringList = ChunkContext.GetMutableFragmentView<FUWMassSteeringFragment>();
		const auto NPCList = ChunkContext.GetFragmentView<FUWMassNPCFragment>();

		for (int32 i = 0; i < NumEntities; ++i)
		{
			const FUWMassGroupFragment& Group = GroupList[i];
			if (!Group.GroupHandle.IsValid() || Group.FormationSlot < 0)
			{
				continue;
			}

			const FUWNPCGroup* GroupData = GroupSys->GetGroup(Group.GroupHandle);
			if (!GroupData)
			{
				continue;
			}

			// Calculate formation offset for this slot
			const FVector FormationTarget = GroupSys->CalculateFormationOffset(
				*GroupData, Group.FormationSlot);

			// Steer toward formation position
			const FVector MyLocation = TransformList[i].GetTransform().GetLocation();
			const FVector ToTarget = FormationTarget - MyLocation;
			const float Distance = ToTarget.Size();

			if (Distance > 50.0f)  // deadzone
			{
				const float Strength = FMath::Min(Distance / 500.0f, 1.0f);
				SteeringList[i].CurrentForce += ToTarget.GetSafeNormal() *
					SteeringList[i].MaxForce * Strength;
			}
		}
	});
}

// ─── Combat Processor ────────────────────────────────────────────

UUWMassCombatProcessor::UUWMassCombatProcessor()
{
	ExecutionOrder.ExecuteInGroup = UE::Mass::ProcessorGroupNames::Tasks;
	ProcessingPhase = EMassProcessingPhase::PrePhysics;
	bRequiresGameThreadExecution = false;
}

void UUWMassCombatProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.Initialize(EntityManager);
	EntityQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FUWMassCombatFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FUWMassSteeringFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FUWMassLODFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.RegisterWithProcessor(*this);
}

void UUWMassCombatProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	// Gather player locations for threat detection
	TArray<FVector> PlayerLocations;
	if (const UWorld* World = EntityManager.GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (const APlayerController* PC = It->Get())
			{
				if (const APawn* Pawn = PC->GetPawn())
				{
					PlayerLocations.Add(Pawn->GetActorLocation());
				}
			}
		}
	}

	EntityQuery.ForEachEntityChunk(Context, [this, &PlayerLocations](FMassExecutionContext& ChunkContext)
	{
		const int32 NumEntities = ChunkContext.GetNumEntities();
		const auto TransformList = ChunkContext.GetFragmentView<FTransformFragment>();
		auto CombatList = ChunkContext.GetMutableFragmentView<FUWMassCombatFragment>();
		auto SteeringList = ChunkContext.GetMutableFragmentView<FUWMassSteeringFragment>();
		const auto LODList = ChunkContext.GetFragmentView<FUWMassLODFragment>();

		for (int32 i = 0; i < NumEntities; ++i)
		{
			FUWMassCombatFragment& Combat = CombatList[i];
			const FVector MyLocation = TransformList[i].GetTransform().GetLocation();
			const float PlayerDist = LODList[i].DistanceToNearestPlayer;
			const float HealthPercent = Combat.HealthNormalized / 255.0f;

			// Simple state machine
			switch (Combat.State)
			{
			case EUWMassCombatState::Idle:
				if (PlayerDist <= AlertRadius)
				{
					Combat.State = EUWMassCombatState::Alert;
				}
				break;

			case EUWMassCombatState::Alert:
				if (PlayerDist <= CombatRadius)
				{
					Combat.State = EUWMassCombatState::Combat;
				}
				else if (PlayerDist > AlertRadius)
				{
					Combat.State = EUWMassCombatState::Idle;
				}
				break;

			case EUWMassCombatState::Combat:
				if (HealthPercent <= FleeHealthThreshold)
				{
					Combat.State = EUWMassCombatState::Fleeing;
				}
				else if (PlayerDist > AlertRadius)
				{
					Combat.State = EUWMassCombatState::Alert;
				}
				else if (!PlayerLocations.IsEmpty())
				{
					// Move toward nearest player
					FVector NearestPlayer = PlayerLocations[0];
					float MinDist = FVector::Dist(MyLocation, NearestPlayer);
					for (int32 p = 1; p < PlayerLocations.Num(); ++p)
					{
						const float D = FVector::Dist(MyLocation, PlayerLocations[p]);
						if (D < MinDist)
						{
							MinDist = D;
							NearestPlayer = PlayerLocations[p];
						}
					}
					Combat.ThreatDirection = (NearestPlayer - MyLocation).GetSafeNormal();
					SteeringList[i].CurrentForce += Combat.ThreatDirection * SteeringList[i].MaxForce * 0.5f;
				}
				break;

			case EUWMassCombatState::Fleeing:
				if (HealthPercent > FleeHealthThreshold && PlayerDist > AlertRadius)
				{
					Combat.State = EUWMassCombatState::Idle;
				}
				else
				{
					// Flee away from threat
					SteeringList[i].CurrentForce -= Combat.ThreatDirection * SteeringList[i].MaxForce;
				}
				break;

			default:
				break;
			}
		}
	});
}

// ─── Visuals Processor ───────────────────────────────────────────

UUWMassVisualsProcessor::UUWMassVisualsProcessor()
{
	ExecutionOrder.ExecuteInGroup = UE::Mass::ProcessorGroupNames::Representation;
	ProcessingPhase = EMassProcessingPhase::PostPhysics;
	bRequiresGameThreadExecution = true;  // ISM updates require game thread
}

void UUWMassVisualsProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.Initialize(EntityManager);
	EntityQuery.AddRequirement<FTransformFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FUWMassNPCFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.AddRequirement<FUWMassLODFragment>(EMassFragmentAccess::ReadOnly);
	EntityQuery.RegisterWithProcessor(*this);
}

void UUWMassVisualsProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	// ISM transform updates are handled by MassRepresentation's built-in
	// UMassRepresentationProcessor when entities have FMassRepresentationFragment.
	// This processor handles UW-specific visual updates (e.g., combat state animations).

	EntityQuery.ForEachEntityChunk(Context, [](FMassExecutionContext& ChunkContext)
	{
		const int32 NumEntities = ChunkContext.GetNumEntities();
		const auto LODList = ChunkContext.GetFragmentView<FUWMassLODFragment>();

		for (int32 i = 0; i < NumEntities; ++i)
		{
			// Ghost-layer entities don't need visual updates
			if (LODList[i].LayerState == EUWNPCLayerState::Ghost)
			{
				continue;
			}

			// ISM transform is already handled by FTransformFragment → MassRepresentation pipeline.
			// Custom visual effects (material changes for combat state, etc.) would go here.
		}
	});
}
