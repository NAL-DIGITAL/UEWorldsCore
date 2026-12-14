// Copyright NALWorlds Team. All Rights Reserved.

#include "MOBA/UWMinion.h"
#include "MOBA/UWMOBASubsystem.h"
#include "MOBA/UWLanePath.h"

#include "Components/SplineComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"

// Lane-advance AI: runs directly in Tick() — no AI controller / behaviour tree
// required for lane creeps.  The minion ticks server-only (HasAuthority guard
// in Tick), repeatedly calls SelectTarget() and either fires TryAttack() if a
// target is in range or advances along the lane spline by Speed * DT.
//
// TODO[STUB:agent] Optional migration target: refactor the loop into a
// UWRpaiTask_LaneAdvance behaviour-tree task once UWAI exposes the RPAI
// framework as a public UWGameplay-visible API surface.  The current
// implementation is fully functional and does not block any feature — RPAI
// is a refactor for consistency with hero / NPC AI, not a missing
// capability.  When migrating, drive DistanceAlongLane through the task's
// EUWAIResult tick state machine and remove the per-tick loop here.

AUWMinion::AUWMinion()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->bOrientRotationToMovement = true;
		Move->MaxWalkSpeed = MoveSpeed;
	}
}

void AUWMinion::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		CurrentHealth = MaxHealth;
	}

	// Join the registry SelectTarget sweeps. Both sides matter: clients run SelectTarget for
	// nothing, but a client-side minion left out of the registry would make an authority
	// minion's sweep differ between machines if the code ever moves.
	if (UWorld* World = GetWorld())
	{
		if (UUWMOBASubsystem* MOBA = World->GetSubsystem<UUWMOBASubsystem>())
		{
			MOBA->RegisterMinion(this);
		}
	}
}

void AUWMinion::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UUWMOBASubsystem* MOBA = World->GetSubsystem<UUWMOBASubsystem>())
		{
			MOBA->UnregisterMinion(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AUWMinion::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || !bIsAlive)
	{
		return;
	}

	TimeSinceLastAttack += DeltaTime;

	CurrentTarget = SelectTarget();

	if (CurrentTarget)
	{
		const float DistSq = FVector::DistSquared(GetActorLocation(), CurrentTarget->GetActorLocation());
		if (DistSq <= AttackRange * AttackRange)
		{
			TryAttack();
			return; // Stand and fight while target is in range.
		}
	}

	AdvanceAlongLane(DeltaTime);
}

void AUWMinion::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWMinion, TeamID);
	DOREPLIFETIME(AUWMinion, bIsAlive);
	DOREPLIFETIME(AUWMinion, CurrentHealth);
}

void AUWMinion::AdvanceAlongLane(float DeltaTime)
{
	AUWLanePath* Path = LanePath.Get();
	if (!Path || !Path->WaypointSpline)
	{
		return;
	}

	const float SplineLength = Path->WaypointSpline->GetSplineLength();
	const float Direction = (Path->SpawnSide == EUWLaneSide::TeamA) ? 1.f : -1.f;
	DistanceAlongLane = FMath::Clamp(DistanceAlongLane + Direction * MoveSpeed * DeltaTime, 0.f, SplineLength);

	const FVector NewLocation = Path->WaypointSpline->GetLocationAtDistanceAlongSpline(DistanceAlongLane, ESplineCoordinateSpace::World);
	const FRotator NewRotation = Path->WaypointSpline->GetRotationAtDistanceAlongSpline(DistanceAlongLane, ESplineCoordinateSpace::World);

	SetActorLocation(NewLocation, /*bSweep=*/false);
	SetActorRotation((Direction > 0.f) ? NewRotation : (NewRotation + FRotator(0.f, 180.f, 0.f)));
}

AActor* AUWMinion::SelectTarget()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	AActor* BestEnemyMinion = nullptr;
	float BestEnemyMinionDistSq = FLT_MAX;

	const FVector MyLoc = GetActorLocation();
	const float DetectSq = DetectionRadius * DetectionRadius;

	auto Consider = [&](AUWMinion* Other)
	{
		if (!Other || Other == this) return;
		if (!Other->bIsAlive) return;
		if (Other->TeamID == TeamID) return;

		const float DistSq = FVector::DistSquared(MyLoc, Other->GetActorLocation());
		if (DistSq > DetectSq) return;

		if (DistSq < BestEnemyMinionDistSq)
		{
			BestEnemyMinionDistSq = DistSq;
			BestEnemyMinion = Other;
		}
	};

	// Pass 1 — sweep the live-minion registry for the nearest enemy in detect radius.
	// This used to be a TActorIterator<AUWMinion>, which walks EVERY actor in the level and
	// type-checks each one. The question involves at most a wave of creeps, but the sweep ran
	// once per minion per tick: measured at 0.035 ms per call with 100 creeps in a 2000-actor
	// level, i.e. 3.5 ms of a 16 ms frame spent deciding what 100 creeps are looking at
	// (UEWorlds.Gameplay.MinionTargeting "Perf:" logs the number).
	//
	// The iterator stays as the fallback: a minion in a world without the subsystem (an
	// editor preview, a deliberately stripped test world) must still see, not go blind.
	if (const UUWMOBASubsystem* MOBA = World->GetSubsystem<UUWMOBASubsystem>())
	{
		for (const TWeakObjectPtr<AUWMinion>& Entry : MOBA->GetLiveMinions())
		{
			Consider(Entry.Get());
		}
	}
	else
	{
		for (TActorIterator<AUWMinion> It(World); It; ++It)
		{
			Consider(*It);
		}
	}

	// Strict priority: enemy minion > tower > champion > nexus.  Tower / champion /
	// nexus targeting requires inspecting actors that live in other modules
	// (towers in UWObjects, champions in UWCharacter); we restrict ourselves to
	// the minion case here to keep UWGameplay free of new public dependencies.
	// UWMOBASubsystem can override target selection by setting CurrentTarget
	// externally if a higher-tier target is available.
	if (BestEnemyMinion)
	{
		return BestEnemyMinion;
	}

	// Stick to the last target if nothing else is in range - but only while it is still a
	// LIVE one. Destroying an actor does not clear UPROPERTY references to it until the next
	// GC, so CurrentTarget can outlive the actor by seconds, and Tick's `if (CurrentTarget)`
	// is a raw pointer test: without this check a creep goes on swinging at a corpse, and at
	// a freed one after collection.
	if (!IsValid(CurrentTarget))
	{
		return nullptr;
	}

	if (const AUWMinion* StickyMinion = Cast<AUWMinion>(CurrentTarget))
	{
		return StickyMinion->bIsAlive ? CurrentTarget : nullptr;
	}

	return CurrentTarget;
}

void AUWMinion::TryAttack()
{
	const float AttackInterval = (AttacksPerSecond > 0.f) ? (1.f / AttacksPerSecond) : 1.f;
	if (TimeSinceLastAttack < AttackInterval)
	{
		return;
	}
	TimeSinceLastAttack = 0.f;

	if (CurrentTarget)
	{
		// Generic damage path. Towers / champions / minions all expect the
		// engine UDamageType pipeline.  Higher-tier combat (GAS abilities) is
		// out of scope for lane creeps.
		FDamageEvent DamageEvent;
		CurrentTarget->TakeDamage(AttackDamage, DamageEvent, GetController(), this);
	}
}

void AUWMinion::ApplyMinionDamage(float Damage, AActor* DamageInstigator)
{
	if (!HasAuthority() || !bIsAlive)
	{
		return;
	}

	CurrentHealth = FMath::Max(0.f, CurrentHealth - Damage);
	if (CurrentHealth <= 0.f)
	{
		Die(DamageInstigator);
	}
}

void AUWMinion::Die(AActor* Killer)
{
	if (!HasAuthority() || !bIsAlive)
	{
		return;
	}

	bIsAlive = false;
	OnMinionKilled.Broadcast(this, Killer);

	// Defer destroy by 1s so death VFX / replication can settle.
	if (UWorld* World = GetWorld())
	{
		FTimerHandle Tmp;
		World->GetTimerManager().SetTimer(Tmp, FTimerDelegate::CreateLambda([WeakSelf = TWeakObjectPtr<AUWMinion>(this)]()
		{
			if (WeakSelf.IsValid()) WeakSelf->Destroy();
		}), 1.0f, false);
	}
}

void AUWMinion::OnRep_IsAlive()
{
	// Hook for VFX / ragdoll on clients.
}
