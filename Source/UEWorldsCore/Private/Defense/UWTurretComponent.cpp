// Copyright NALWorlds Team. All Rights Reserved.

#include "Defense/UWTurretComponent.h"
#include "Interfaces/UWTeamMember.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "EngineUtils.h" // TActorIterator

UUWTurretComponent::UUWTurretComponent()
{
	// We drive logic from TickComponent in a live game; tests call TickTurret() directly.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	SetIsReplicatedByDefault(false); // logic is server-authoritative; results replicate via the host actor's state
}

void UUWTurretComponent::BeginPlay()
{
	Super::BeginPlay();

	// WHY: only the authority simulates targeting/firing. Clients let it idle.
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		PrimaryComponentTick.SetTickFunctionEnable(false);
	}
}

void UUWTurretComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CurrentTarget.Reset();
	Super::EndPlay(EndPlayReason);
}

void UUWTurretComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AActor* Owner = GetOwner();
	if (Owner && Owner->HasAuthority())
	{
		TickTurret(DeltaTime);
	}
}

int32 UUWTurretComponent::GetTurretTeamId() const
{
	// Prefer the host actor's team so a tower/vehicle/character drives its turret automatically.
	if (const AActor* Owner = GetOwner())
	{
		if (Owner->Implements<UUWTeamMember>())
		{
			return IUWTeamMember::Execute_GetTeamId(Owner);
		}
	}
	return OverrideTeamId;
}

bool UUWTurretComponent::IsValidEnemyInRange(AActor* Target) const
{
	if (!IsValid(Target))
	{
		return false;
	}

	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}

	// Range first, for the same reason as in AcquireTarget: this is called every tick for the
	// sticky target, and a target that has walked out of range is the common case.
	const float DistSq = FVector::DistSquared(Owner->GetActorLocation(), Target->GetActorLocation());
	if (DistSq > (AttackRange * AttackRange))
	{
		return false;
	}

	// Must be damageable + team-aware to be a meaningful enemy.
	if (!Target->Implements<UUWDamageable>() || !Target->Implements<UUWTeamMember>())
	{
		return false;
	}

	// Real different team only: never fire when either side is neutral (-1) or same team.
	const int32 MyTeam = GetTurretTeamId();
	const int32 TheirTeam = IUWTeamMember::Execute_GetTeamId(Target);
	return !(MyTeam < 0 || TheirTeam < 0 || MyTeam == TheirTeam);
}

AActor* UUWTurretComponent::AcquireTarget() const
{
	const AActor* Owner = GetOwner();
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!Owner || !World)
	{
		return nullptr;
	}

	const int32 MyTeam = GetTurretTeamId();
	if (MyTeam < 0)
	{
		// Neutral turret has no enemies.
		return nullptr;
	}

	const FVector Origin = Owner->GetActorLocation();
	const float AcquireRadiusSq = AcquireRadius * AcquireRadius;

	AActor* Best = nullptr;
	// Seed extreme so the first valid candidate always wins for either priority.
	float BestDistSq = (Priority == EUWTurretTargetPriority::Furthest) ? -1.f : FLT_MAX;

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Candidate = *It;
		if (!IsValid(Candidate) || Candidate == Owner)
		{
			continue;
		}

		// Distance FIRST. This is a subtraction and a dot product; the two Implements<>
		// queries below are interface-table lookups and Execute_GetTeamId is a UFunction
		// dispatch through ProcessEvent, which is orders of magnitude more expensive. Since
		// every condition here is an AND, the order is free to choose - and choosing it
		// badly is what made this loop cost 5.9 ms per call in a 2000-actor level
		// (UW.Defense.Turret.Perf measures it). Out-of-range actors are the overwhelming
		// majority in any real level, so they must be rejected before we pay for anything.
		const float DistSq = FVector::DistSquared(Origin, Candidate->GetActorLocation());
		if (DistSq > AcquireRadiusSq)
		{
			continue;
		}

		// Must implement BOTH interfaces to be a valid target.
		if (!Candidate->Implements<UUWDamageable>() || !Candidate->Implements<UUWTeamMember>())
		{
			continue;
		}

		// Enemy = real, different team (skip neutral/same).
		const int32 TheirTeam = IUWTeamMember::Execute_GetTeamId(Candidate);
		if (TheirTeam < 0 || TheirTeam == MyTeam)
		{
			continue;
		}

		if (Priority == EUWTurretTargetPriority::Furthest)
		{
			if (DistSq > BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Candidate;
			}
		}
		else // Nearest
		{
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Candidate;
			}
		}
	}

	return Best;
}

void UUWTurretComponent::TickTurret(float DeltaTime)
{
	// Server-authority guard so this is safe to call anywhere.
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	// 1) Resolve the target. Sticky: keep the current one while it is still a live, in-range enemy.
	AActor* Target = nullptr;
	if (bStickyTarget && IsValidEnemyInRange(CurrentTarget.Get()))
	{
		Target = CurrentTarget.Get();
	}
	else
	{
		Target = AcquireTarget();
		if (Target != CurrentTarget.Get())
		{
			CurrentTarget = Target;
			AttackTimer = 0.f; // reset cadence on a fresh lock so the first shot respects AttackInterval
			if (Target)
			{
				OnTargetAcquired.Broadcast(Target);
			}
		}
	}

	// 2) Fire on cadence if we have a target in range.
	if (Target && IsValidEnemyInRange(Target))
	{
		AttackTimer += DeltaTime;
		if (AttackTimer >= AttackInterval)
		{
			AttackTimer = 0.f;
			FireAt(Target);
		}
	}
	else
	{
		// No valid target in range: do not bank charge.
		AttackTimer = 0.f;
	}
}

void UUWTurretComponent::FireAt(AActor* Target)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || !IsValid(Target))
	{
		return;
	}

	if (!Target->Implements<UUWDamageable>())
	{
		return;
	}

	FUWDamageContext Ctx;
	Ctx.Instigator = Owner;
	Ctx.DamageCauser = Owner;
	Ctx.BaseDamage = Damage;
	Ctx.DamageType = DamageType;
	Ctx.HitLocation = Target->GetActorLocation();

	IUWDamageable::Execute_ApplyDamage(Target, Ctx);
	OnFired.Broadcast(Target, Damage);
}
