// Copyright NALWorlds Team. All Rights Reserved.

#include "Companion/UWCompanionComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/OverlapResult.h"
#include "Net/UnrealNetwork.h"

UUWCompanionComponent::UUWCompanionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.05f; // 20Hz tick for movement smoothness
	SetIsReplicatedByDefault(true);
}

void UUWCompanionComponent::BeginPlay()
{
	Super::BeginPlay();

	// Initialize runtime stats from definition base stats
	Stats = Definition.BaseStats;
}

void UUWCompanionComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWCompanionComponent, OwnerPlayerID);
	DOREPLIFETIME(UUWCompanionComponent, CurrentState);
	DOREPLIFETIME(UUWCompanionComponent, CurrentMood);
	DOREPLIFETIME(UUWCompanionComponent, Stats);
}

// ========== Replication Callbacks ==========

void UUWCompanionComponent::OnRep_OwnerPlayerID()
{
	// Client-side update when ownership changes
}

void UUWCompanionComponent::OnRep_CurrentState()
{
	OnCompanionStateChanged.Broadcast(GetOwner(), CurrentState);
}

void UUWCompanionComponent::OnRep_CurrentMood()
{
	// Client-side mood update — animations can read CurrentMood directly
}

// ========== Ownership ==========

void UUWCompanionComponent::SetCompanionOwner(const FUniqueNetIdRepl& NewOwnerID)
{
	OwnerPlayerID = NewOwnerID;
	bIsWild = false;
}

// ========== State Machine ==========

void UUWCompanionComponent::SetState(EUWCompanionState NewState)
{
	if (CurrentState == NewState)
	{
		return;
	}

	// Dead companions cannot change state (must be revived first)
	if (CurrentState == EUWCompanionState::Dead && NewState != EUWCompanionState::Idle)
	{
		return;
	}

	// If leaving Mounted state, detach rider
	if (CurrentState == EUWCompanionState::Mounted && NewState != EUWCompanionState::Mounted)
	{
		if (CurrentRider.IsValid())
		{
			Dismount();
		}
	}

	const EUWCompanionState OldState = CurrentState;
	CurrentState = NewState;

	// Clear attack target when leaving attack state
	if (OldState == EUWCompanionState::Attacking && NewState != EUWCompanionState::Attacking)
	{
		AttackTarget = nullptr;
	}

	OnCompanionStateChanged.Broadcast(GetOwner(), CurrentState);
}

// ========== Commands ==========

void UUWCompanionComponent::CommandFollow(AActor* Target)
{
	if (!IsAlive() || !Target)
	{
		return;
	}

	FollowTarget = Target;
	SetState(EUWCompanionState::Following);
}

void UUWCompanionComponent::CommandStay()
{
	if (!IsAlive())
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (Owner)
	{
		GuardLocation = Owner->GetActorLocation();
	}
	SetState(EUWCompanionState::Guarding);
}

void UUWCompanionComponent::CommandAttack(AActor* Target)
{
	if (!IsAlive() || !Target)
	{
		return;
	}

	// Only Combat role companions can attack on command
	if (Definition.Role != EUWCompanionRole::Combat)
	{
		return;
	}

	AttackTarget = Target;
	SetState(EUWCompanionState::Attacking);
}

void UUWCompanionComponent::CommandReturn()
{
	if (!IsAlive())
	{
		return;
	}

	// Find owner character in the world by matching OwnerPlayerID
	AActor* OwnerActor = nullptr;
	if (const UWorld* World = GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (const APlayerController* PC = It->Get())
			{
				if (const APlayerState* PS = PC->GetPlayerState<APlayerState>())
				{
					const FUniqueNetIdRepl& PlayerID = PS->GetUniqueId();
					if (OwnerPlayerID == PlayerID)
					{
						if (APawn* Pawn = PC->GetPawn())
						{
							OwnerActor = Pawn;
							break;
						}
					}
				}
			}
		}

		// Fallback for standalone/PIE: if no match by UniqueNetId, use FollowTarget or first player
		if (!OwnerActor && FollowTarget.IsValid())
		{
			OwnerActor = FollowTarget.Get();
		}
	}

	if (OwnerActor)
	{
		FollowTarget = OwnerActor;
		SetState(EUWCompanionState::Following);
	}
}

void UUWCompanionComponent::Dismiss()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// If mounted, dismount first
	if (CurrentRider.IsValid())
	{
		Dismount();
	}

	SetState(EUWCompanionState::Idle);
	Owner->Destroy();
}

void UUWCompanionComponent::Feed(FName ItemID)
{
	if (!IsAlive())
	{
		return;
	}

	// Restore hunger (reduce by configured amount, clamped)
	Stats.Hunger = FMath::Max(0.0f, Stats.Hunger - FeedHungerRestore);

	// Increase loyalty by configured bonus (clamped to 100)
	Stats.Loyalty = FMath::Min(100.0f, Stats.Loyalty + FeedLoyaltyBonus);

	// Feeding always improves mood
	if (CurrentMood == EUWCompanionMood::Hungry || CurrentMood == EUWCompanionMood::Sad)
	{
		CurrentMood = EUWCompanionMood::Happy;
	}
}

bool UUWCompanionComponent::TryTame(AActor* Player, FName ItemID)
{
	if (!bIsWild || !Player)
	{
		return false;
	}

	if (!Definition.bTameable)
	{
		return false;
	}

	// Check required taming item
	if (Definition.TamingItemID != NAME_None && ItemID != Definition.TamingItemID)
	{
		return false;
	}

	// Taming success probability: higher difficulty = lower base chance.
	// Formula: SuccessChance = 1.0 - TamingDifficulty (can be extended with player skill, etc.)
	const float SuccessChance = 1.0f - Definition.TamingDifficulty;
	const float Roll = FMath::FRand();

	if (Roll > SuccessChance)
	{
		// Taming failed — companion becomes scared
		CurrentMood = EUWCompanionMood::Scared;
		return false;
	}

	// Taming succeeded
	bIsWild = false;

	// Extract player's unique net ID if available
	if (const APawn* PlayerPawn = Cast<APawn>(Player))
	{
		if (const APlayerState* PS = PlayerPawn->GetPlayerState())
		{
			OwnerPlayerID = PS->GetUniqueId();
		}
	}

	Stats.Loyalty = 30.0f; // Start with moderate loyalty
	CurrentMood = EUWCompanionMood::Neutral;

	OnCompanionTamed.Broadcast(GetOwner(), Player);

	// Auto-follow the tamer
	CommandFollow(Player);

	return true;
}

// ========== Mount ==========

bool UUWCompanionComponent::Mount(ACharacter* Rider)
{
	if (!Rider || !IsAlive())
	{
		return false;
	}

	if (!Definition.bMountable)
	{
		return false;
	}

	if (CurrentState == EUWCompanionState::Mounted)
	{
		return false; // Already mounted
	}

	AActor* CompanionActor = GetOwner();
	if (!CompanionActor)
	{
		return false;
	}

	// Attach rider to mount socket
	const FName SocketName = Definition.MountSocket != NAME_None ? Definition.MountSocket : FName(TEXT("MountSocket"));

	USceneComponent* AttachParent = CompanionActor->GetRootComponent();

	// Prefer skeletal mesh component for socket attachment
	if (USkeletalMeshComponent* SkelMesh = CompanionActor->FindComponentByClass<USkeletalMeshComponent>())
	{
		if (SkelMesh->DoesSocketExist(SocketName))
		{
			AttachParent = SkelMesh;
		}
	}

	Rider->AttachToComponent(AttachParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SocketName);

	// Disable rider's own movement
	if (UCharacterMovementComponent* RiderMovement = Rider->GetCharacterMovement())
	{
		RiderMovement->SetMovementMode(MOVE_None);
	}

	CurrentRider = Rider;
	bMountSprinting = false;
	SetState(EUWCompanionState::Mounted);

	OnCompanionMounted.Broadcast(CompanionActor, Rider);

	return true;
}

void UUWCompanionComponent::Dismount()
{
	ACharacter* Rider = CurrentRider.Get();
	if (!Rider)
	{
		CurrentRider = nullptr;
		if (CurrentState == EUWCompanionState::Mounted)
		{
			SetState(EUWCompanionState::Idle);
		}
		return;
	}

	AActor* CompanionActor = GetOwner();

	// Detach rider
	Rider->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	// Restore rider's movement
	if (UCharacterMovementComponent* RiderMovement = Rider->GetCharacterMovement())
	{
		RiderMovement->SetMovementMode(MOVE_Walking);
	}

	// Place rider beside the mount
	if (CompanionActor)
	{
		const FVector MountLocation = CompanionActor->GetActorLocation();
		const FVector DismountOffset = CompanionActor->GetActorRightVector() * 150.0f;
		Rider->SetActorLocation(MountLocation + DismountOffset, false, nullptr, ETeleportType::TeleportPhysics);
	}

	ACharacter* PreviousRider = Rider;
	CurrentRider = nullptr;
	bMountSprinting = false;

	SetState(EUWCompanionState::Idle);

	OnCompanionDismounted.Broadcast(CompanionActor, PreviousRider);
}

// ========== Damage ==========

void UUWCompanionComponent::ApplyDamage(float DamageAmount, AActor* DamageCauser)
{
	if (!IsAlive() || DamageAmount <= 0.0f)
	{
		return;
	}

	Stats.CurrentHealth = FMath::Max(0.0f, Stats.CurrentHealth - DamageAmount);

	// Being attacked makes the companion angry
	if (CurrentMood != EUWCompanionMood::Scared)
	{
		CurrentMood = EUWCompanionMood::Angry;
	}

	if (Stats.CurrentHealth <= 0.0f)
	{
		// Companion died
		if (CurrentRider.IsValid())
		{
			Dismount();
		}
		SetState(EUWCompanionState::Dead);
		OnCompanionDied.Broadcast(GetOwner(), DamageCauser);
	}
	else if (Definition.Role == EUWCompanionRole::Combat && DamageCauser &&
	         CurrentState != EUWCompanionState::Mounted)
	{
		// Combat companions auto-retaliate when attacked
		if (CurrentState != EUWCompanionState::Attacking || !AttackTarget.IsValid())
		{
			AttackTarget = DamageCauser;
			SetState(EUWCompanionState::Attacking);
		}
	}
}

void UUWCompanionComponent::Revive(float HealthPercent)
{
	if (CurrentState != EUWCompanionState::Dead)
	{
		return;
	}

	Stats.CurrentHealth = Stats.MaxHealth * FMath::Clamp(HealthPercent, 0.1f, 1.0f);
	CurrentMood = EUWCompanionMood::Sad;
	SetState(EUWCompanionState::Idle);
}

// ========== Tick ==========

void UUWCompanionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Only tick logic on server (or standalone)
	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		return;
	}

	// Dead companions don't tick
	if (CurrentState == EUWCompanionState::Dead)
	{
		return;
	}

	// Update hunger and mood on all living companions
	TickHunger(DeltaTime);

	// Advance attack cooldown
	if (AttackCooldownTimer > 0.0f)
	{
		AttackCooldownTimer -= DeltaTime;
	}

	// State-specific behavior
	switch (CurrentState)
	{
	case EUWCompanionState::Following:
		TickFollowing(DeltaTime);
		break;
	case EUWCompanionState::Guarding:
		TickGuarding(DeltaTime);
		break;
	case EUWCompanionState::Attacking:
		TickAttacking(DeltaTime);
		break;
	case EUWCompanionState::Mounted:
		TickMounted(DeltaTime);
		break;
	case EUWCompanionState::Resting:
		TickResting(DeltaTime);
		break;
	case EUWCompanionState::Idle:
		// Idle: do nothing, just exist
		break;
	default:
		break;
	}

	// Update mood based on current stats
	UpdateMood();
}

void UUWCompanionComponent::TickFollowing(float DeltaTime)
{
	AActor* Target = FollowTarget.Get();
	if (!Target)
	{
		SetState(EUWCompanionState::Idle);
		return;
	}

	const FVector TargetLocation = Target->GetActorLocation();
	MoveToward(TargetLocation, DeltaTime, FollowDistance);

	// Face toward the follow target when close
	AActor* Owner = GetOwner();
	if (Owner)
	{
		const float DistSq = FVector::DistSquared(Owner->GetActorLocation(), TargetLocation);
		if (DistSq < FMath::Square(FollowDistance * 2.0f))
		{
			const FVector Direction = (TargetLocation - Owner->GetActorLocation()).GetSafeNormal2D();
			if (!Direction.IsNearlyZero())
			{
				Owner->SetActorRotation(Direction.Rotation());
			}
		}
	}
}

void UUWCompanionComponent::TickGuarding(float DeltaTime)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	const FVector CurrentLocation = Owner->GetActorLocation();
	const float DistFromGuardPoint = FVector::Dist(CurrentLocation, GuardLocation);

	// If too far from guard point, move back
	if (DistFromGuardPoint > GuardRadius * 0.5f)
	{
		MoveToward(GuardLocation, DeltaTime, 50.0f);
	}

	// Combat companions scan for hostiles while guarding
	if (Definition.Role == EUWCompanionRole::Combat)
	{
		// Simple proximity-based hostile detection via overlap check
		// In a full implementation, this would use UWAIPerceptionComponent.
		// For now, we check if any pawn within GuardRadius is not the owner.
		if (const UWorld* World = GetWorld())
		{
			TArray<FOverlapResult> Overlaps;
			FCollisionQueryParams QueryParams;
			QueryParams.AddIgnoredActor(Owner);

			// Find owner pawn to ignore
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				if (const APlayerController* PC = It->Get())
				{
					if (APawn* Pawn = PC->GetPawn())
					{
						QueryParams.AddIgnoredActor(Pawn);
					}
				}
			}

			World->OverlapMultiByChannel(
				Overlaps,
				GuardLocation,
				FQuat::Identity,
				ECC_Pawn,
				FCollisionShape::MakeSphere(GuardRadius),
				QueryParams);

			for (const FOverlapResult& Overlap : Overlaps)
			{
				AActor* OverlappedActor = Overlap.GetActor();
				if (OverlappedActor && OverlappedActor != Owner)
				{
					// Found a potential hostile — attack it
					AttackTarget = OverlappedActor;
					SetState(EUWCompanionState::Attacking);
					return;
				}
			}
		}
	}
}

void UUWCompanionComponent::TickAttacking(float DeltaTime)
{
	AActor* Target = AttackTarget.Get();
	AActor* Owner = GetOwner();
	if (!Target || !Owner)
	{
		// Target lost — return to following or idle
		if (FollowTarget.IsValid())
		{
			SetState(EUWCompanionState::Following);
		}
		else
		{
			SetState(EUWCompanionState::Idle);
		}
		return;
	}

	const FVector CurrentLocation = Owner->GetActorLocation();
	const FVector TargetLocation = Target->GetActorLocation();
	const float Distance = FVector::Dist(CurrentLocation, TargetLocation);

	// Move toward target if out of attack range
	if (Distance > AttackRange)
	{
		MoveToward(TargetLocation, DeltaTime, AttackRange * 0.8f);
		return;
	}

	// Face the target
	const FVector Direction = (TargetLocation - CurrentLocation).GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		Owner->SetActorRotation(Direction.Rotation());
	}

	// Attack if cooldown elapsed
	if (AttackCooldownTimer <= 0.0f)
	{
		// Apply damage to target
		FDamageEvent DamageEvent;
		Target->TakeDamage(Stats.AttackDamage, DamageEvent, nullptr, Owner);

		AttackCooldownTimer = AttackCooldown;

		// Check if target is still alive (simple health check)
		// If target is a character with health, check via TakeDamage return.
		// For simplicity, check if the actor was destroyed.
		if (!IsValid(Target))
		{
			AttackTarget = nullptr;
			if (FollowTarget.IsValid())
			{
				SetState(EUWCompanionState::Following);
			}
			else
			{
				SetState(EUWCompanionState::Idle);
			}
		}
	}
}

void UUWCompanionComponent::TickMounted(float DeltaTime)
{
	// Handle mount stamina: drain while sprinting, regen otherwise
	if (bMountSprinting)
	{
		Stats.StaminaCurrent = FMath::Max(0.0f, Stats.StaminaCurrent - StaminaDrainRate * DeltaTime);
		if (Stats.StaminaCurrent <= 0.0f)
		{
			bMountSprinting = false;
		}
	}
	else
	{
		Stats.StaminaCurrent = FMath::Min(Stats.StaminaMax, Stats.StaminaCurrent + StaminaRegenRate * DeltaTime);
	}

	// Movement when mounted is driven by the rider's input through UWMountComponent.
	// This tick only manages stamina.
}

void UUWCompanionComponent::TickResting(float DeltaTime)
{
	// Regenerate health while resting
	if (Stats.CurrentHealth < Stats.MaxHealth)
	{
		Stats.CurrentHealth = FMath::Min(Stats.MaxHealth, Stats.CurrentHealth + RestingHealthRegen * DeltaTime);
	}

	// Restore stamina while resting
	Stats.StaminaCurrent = FMath::Min(Stats.StaminaMax, Stats.StaminaCurrent + StaminaRegenRate * DeltaTime);

	// If fully healed, transition to idle
	if (Stats.CurrentHealth >= Stats.MaxHealth && Stats.StaminaCurrent >= Stats.StaminaMax)
	{
		SetState(EUWCompanionState::Idle);
	}
}

void UUWCompanionComponent::TickHunger(float DeltaTime)
{
	// Hunger increases over time
	Stats.Hunger = FMath::Min(100.0f, Stats.Hunger + HungerDrainRate * DeltaTime);

	// When hunger reaches 100 (starving), loyalty decreases
	if (Stats.Hunger >= 100.0f)
	{
		Stats.Loyalty = FMath::Max(0.0f, Stats.Loyalty - LoyaltyLossRate * DeltaTime);
	}
}

void UUWCompanionComponent::UpdateMood()
{
	// Priority-based mood determination:
	// Dead > Hungry > Scared > Angry > Sad > Happy > Neutral

	if (!IsAlive())
	{
		return; // Dead companions keep their last mood
	}

	if (Stats.Hunger >= 80.0f)
	{
		CurrentMood = EUWCompanionMood::Hungry;
	}
	else if (Stats.GetHealthPercent() < 0.3f)
	{
		CurrentMood = EUWCompanionMood::Scared;
	}
	else if (CurrentState == EUWCompanionState::Attacking)
	{
		CurrentMood = EUWCompanionMood::Angry;
	}
	else if (Stats.Loyalty < 20.0f)
	{
		CurrentMood = EUWCompanionMood::Sad;
	}
	else if (Stats.Loyalty > 70.0f && Stats.Hunger < 30.0f)
	{
		CurrentMood = EUWCompanionMood::Happy;
	}
	else
	{
		CurrentMood = EUWCompanionMood::Neutral;
	}
}

void UUWCompanionComponent::MoveToward(const FVector& TargetLocation, float DeltaTime, float AcceptanceRadius)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	const FVector CurrentLocation = Owner->GetActorLocation();
	const FVector ToTarget = TargetLocation - CurrentLocation;
	const float Distance = ToTarget.Size();

	if (Distance <= AcceptanceRadius)
	{
		return; // Close enough
	}

	const FVector Direction = ToTarget / Distance; // Normalized

	// Arrival behavior: slow down when approaching the acceptance radius
	const float SlowdownDistance = AcceptanceRadius * 2.0f;
	float SpeedMultiplier = 1.0f;
	if (Distance < SlowdownDistance && SlowdownDistance > 0.0f)
	{
		SpeedMultiplier = FMath::Clamp((Distance - AcceptanceRadius) / (SlowdownDistance - AcceptanceRadius), 0.1f, 1.0f);
	}

	const float Speed = Stats.MoveSpeed * SpeedMultiplier;
	const FVector Displacement = Direction * Speed * DeltaTime;

	// Don't overshoot
	const FVector NewLocation = (Displacement.Size() >= Distance - AcceptanceRadius)
		? CurrentLocation + Direction * FMath::Max(0.0f, Distance - AcceptanceRadius)
		: CurrentLocation + Displacement;

	Owner->SetActorLocation(NewLocation, true); // Sweep for collisions

	// Rotate to face movement direction
	if (!Direction.IsNearlyZero())
	{
		const FRotator TargetRotation = Direction.GetSafeNormal2D().Rotation();
		const FRotator SmoothedRotation = FMath::RInterpTo(Owner->GetActorRotation(), TargetRotation, DeltaTime, 8.0f);
		Owner->SetActorRotation(SmoothedRotation);
	}
}
