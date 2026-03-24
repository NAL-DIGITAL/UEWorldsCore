// Copyright NALWorlds Team. All Rights Reserved.

#include "Building/UWStructuralIntegrityComponent.h"
#include "UWGameplay.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "TimerManager.h"
#include "CollisionQueryParams.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"

UUWStructuralIntegrityComponent::UUWStructuralIntegrityComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWStructuralIntegrityComponent::BeginPlay()
{
	Super::BeginPlay();

	// Initialize default tiers if none configured
	InitializeDefaultMaterialTiers();

	// Set up initial health from material tier
	const FUWMaterialTier Tier = GetMaterialTier();
	MaxHealth = Tier.MaxHealth;
	CurrentHealth = MaxHealth;

	// Auto-detect ground contact
	if (CheckGroundContact())
	{
		bIsGrounded = true;
		DistanceFromGround = 0;
	}

	// Auto-detect nearby support connections on server
	if (GetOwnerRole() == ROLE_Authority)
	{
		AutoDetectSupportConnections();
		CalculateStability();
	}
}

void UUWStructuralIntegrityComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWStructuralIntegrityComponent, CurrentHealth);
	DOREPLIFETIME(UUWStructuralIntegrityComponent, bIsStable);
	DOREPLIFETIME(UUWStructuralIntegrityComponent, CurrentMaterial);
}

// ============================================================================
// Stability
// ============================================================================

void UUWStructuralIntegrityComponent::CalculateStability()
{
	CleanupStaleConnections();

	const bool bWasStable = bIsStable;

	// Grounded pieces are always stable
	if (bIsGrounded)
	{
		DistanceFromGround = 0;
		bIsStable = true;

		if (bWasStable != bIsStable)
		{
			OnStabilityChanged.Broadcast(bIsStable);
		}
		return;
	}

	// BFS to find shortest path to any grounded node
	const int32 Distance = BFSDistanceToGround();

	if (Distance < 0 || Distance > MaxSupportDistance)
	{
		// No valid path to ground, or too far away
		bIsStable = false;
		DistanceFromGround = (Distance < 0) ? MaxSupportDistance + 1 : Distance;
	}
	else
	{
		bIsStable = true;
		DistanceFromGround = Distance;
	}

	if (bWasStable != bIsStable)
	{
		OnStabilityChanged.Broadcast(bIsStable);

		if (!bIsStable)
		{
			UE_LOG(LogUWGameplay, Log, TEXT("UWStructuralIntegrity: %s became unstable (dist=%d, max=%d)"),
				*GetOwner()->GetName(), DistanceFromGround, MaxSupportDistance);
		}
	}
}

bool UUWStructuralIntegrityComponent::CheckGroundContact() const
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	FVector Start = Owner->GetActorLocation();
	FVector End = Start - FVector(0.0f, 0.0f, GroundTraceDistance);

	FHitResult HitResult;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Owner);

	// Trace for WorldStatic channel — terrain, landscape, static geometry
	if (World->LineTraceSingleByChannel(HitResult, Start, End, ECC_WorldStatic, QueryParams))
	{
		// Check that the hit actor is NOT another building piece with a structural integrity component
		AActor* HitActor = HitResult.GetActor();
		if (HitActor)
		{
			UUWStructuralIntegrityComponent* OtherIntegrity = HitActor->FindComponentByClass<UUWStructuralIntegrityComponent>();
			if (OtherIntegrity)
			{
				// Hit another building piece — not ground contact
				return false;
			}
		}

		return true;
	}

	return false;
}

void UUWStructuralIntegrityComponent::AddSupportConnection(AActor* Other)
{
	if (!Other || Other == GetOwner())
	{
		return;
	}

	UUWStructuralIntegrityComponent* OtherComp = Other->FindComponentByClass<UUWStructuralIntegrityComponent>();
	if (!OtherComp)
	{
		return;
	}

	// Add mutual connection: this supports Other (Other is above/dependent)
	// and Other is supported by this

	// Check if we already have this connection
	bool bAlreadySupporting = SupportedActors.ContainsByPredicate([Other](const TWeakObjectPtr<AActor>& Weak)
	{
		return Weak.Get() == Other;
	});

	bool bAlreadySupportedBy = SupportingActors.ContainsByPredicate([Other](const TWeakObjectPtr<AActor>& Weak)
	{
		return Weak.Get() == Other;
	});

	// Determine relative vertical position to decide support direction
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	const float MyZ = Owner->GetActorLocation().Z;
	const float OtherZ = Other->GetActorLocation().Z;

	if (OtherZ > MyZ + 1.0f)
	{
		// Other is above us → we support Other
		if (!bAlreadySupporting)
		{
			SupportedActors.Add(TWeakObjectPtr<AActor>(Other));
		}
		if (!OtherComp->SupportingActors.ContainsByPredicate([Owner](const TWeakObjectPtr<AActor>& Weak)
		{
			return Weak.Get() == Owner;
		}))
		{
			OtherComp->SupportingActors.Add(TWeakObjectPtr<AActor>(Owner));
		}
	}
	else if (OtherZ < MyZ - 1.0f)
	{
		// Other is below us → Other supports us
		if (!bAlreadySupportedBy)
		{
			SupportingActors.Add(TWeakObjectPtr<AActor>(Other));
		}
		if (!OtherComp->SupportedActors.ContainsByPredicate([Owner](const TWeakObjectPtr<AActor>& Weak)
		{
			return Weak.Get() == Owner;
		}))
		{
			OtherComp->SupportedActors.Add(TWeakObjectPtr<AActor>(Owner));
		}
	}
	else
	{
		// Same height — mutual lateral support (both support each other)
		if (!bAlreadySupportedBy)
		{
			SupportingActors.Add(TWeakObjectPtr<AActor>(Other));
		}
		if (!bAlreadySupporting)
		{
			SupportedActors.Add(TWeakObjectPtr<AActor>(Other));
		}

		if (!OtherComp->SupportingActors.ContainsByPredicate([Owner](const TWeakObjectPtr<AActor>& Weak)
		{
			return Weak.Get() == Owner;
		}))
		{
			OtherComp->SupportingActors.Add(TWeakObjectPtr<AActor>(Owner));
		}
		if (!OtherComp->SupportedActors.ContainsByPredicate([Owner](const TWeakObjectPtr<AActor>& Weak)
		{
			return Weak.Get() == Owner;
		}))
		{
			OtherComp->SupportedActors.Add(TWeakObjectPtr<AActor>(Owner));
		}
	}

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWStructuralIntegrity: Connected %s <-> %s"),
		*Owner->GetName(), *Other->GetName());
}

void UUWStructuralIntegrityComponent::RemoveSupportConnection(AActor* Other)
{
	if (!Other)
	{
		return;
	}

	AActor* Owner = GetOwner();

	// Remove Other from our lists
	SupportingActors.RemoveAll([Other](const TWeakObjectPtr<AActor>& Weak)
	{
		return Weak.Get() == Other;
	});
	SupportedActors.RemoveAll([Other](const TWeakObjectPtr<AActor>& Weak)
	{
		return Weak.Get() == Other;
	});

	// Remove us from Other's lists
	UUWStructuralIntegrityComponent* OtherComp = Other->FindComponentByClass<UUWStructuralIntegrityComponent>();
	if (OtherComp && Owner)
	{
		OtherComp->SupportingActors.RemoveAll([Owner](const TWeakObjectPtr<AActor>& Weak)
		{
			return Weak.Get() == Owner;
		});
		OtherComp->SupportedActors.RemoveAll([Owner](const TWeakObjectPtr<AActor>& Weak)
		{
			return Weak.Get() == Owner;
		});
	}

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWStructuralIntegrity: Disconnected %s <-> %s"),
		Owner ? *Owner->GetName() : TEXT("null"), *Other->GetName());
}

void UUWStructuralIntegrityComponent::OnSupportRemoved()
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	CalculateStability();

	if (!bIsStable)
	{
		// Schedule collapse with delay based on distance from the destruction origin
		const float Delay = FMath::Max(0.05f, CollapseDelayPerHop * static_cast<float>(DistanceFromGround));

		GetWorld()->GetTimerManager().SetTimer(
			CollapseTimerHandle,
			this,
			&UUWStructuralIntegrityComponent::Collapse,
			Delay,
			false
		);
	}
}

void UUWStructuralIntegrityComponent::Collapse()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWStructuralIntegrity: %s collapsing"), *Owner->GetName());

	// Broadcast event before destruction
	OnCollapsed.Broadcast(Owner);

	// Cascade to all pieces we support
	CascadeCollapseToSupported(DistanceFromGround);

	// Remove ourselves from all connections before destruction
	TArray<TWeakObjectPtr<AActor>> AllConnected;
	AllConnected.Append(SupportingActors);
	AllConnected.Append(SupportedActors);

	for (const TWeakObjectPtr<AActor>& WeakActor : AllConnected)
	{
		AActor* ConnectedActor = WeakActor.Get();
		if (!ConnectedActor)
		{
			continue;
		}

		UUWStructuralIntegrityComponent* OtherComp = ConnectedActor->FindComponentByClass<UUWStructuralIntegrityComponent>();
		if (OtherComp)
		{
			OtherComp->SupportingActors.RemoveAll([Owner](const TWeakObjectPtr<AActor>& Weak)
			{
				return Weak.Get() == Owner;
			});
			OtherComp->SupportedActors.RemoveAll([Owner](const TWeakObjectPtr<AActor>& Weak)
			{
				return Weak.Get() == Owner;
			});
		}
	}

	SupportingActors.Empty();
	SupportedActors.Empty();

	// Destroy the actor
	Owner->Destroy();
}

void UUWStructuralIntegrityComponent::AutoDetectSupportConnections()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Sphere overlap to find nearby building pieces
	FCollisionShape SphereShape;
	SphereShape.SetSphere(SupportDetectionRadius);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Owner);

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByChannel(
		Overlaps,
		Owner->GetActorLocation(),
		FQuat::Identity,
		ECC_WorldStatic,
		SphereShape,
		QueryParams
	);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* OtherActor = Overlap.GetActor();
		if (!OtherActor || OtherActor == Owner)
		{
			continue;
		}

		// Only connect to other building pieces (those with structural integrity components)
		UUWStructuralIntegrityComponent* OtherComp = OtherActor->FindComponentByClass<UUWStructuralIntegrityComponent>();
		if (OtherComp)
		{
			AddSupportConnection(OtherActor);
		}
	}
}

// ============================================================================
// Materials & Health
// ============================================================================

bool UUWStructuralIntegrityComponent::UpgradeMaterial(EUWBuildingMaterial NewMaterial)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return false;
	}

	// Can only upgrade, not downgrade
	if (static_cast<uint8>(NewMaterial) <= static_cast<uint8>(CurrentMaterial))
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWStructuralIntegrity: Cannot downgrade from %d to %d"),
			static_cast<uint8>(CurrentMaterial), static_cast<uint8>(NewMaterial));
		return false;
	}

	if (bIsUpgrading)
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWStructuralIntegrity: Already upgrading"));
		return false;
	}

	const FUWMaterialTier NewTier = GetMaterialTierFor(NewMaterial);

	// Check upgrade time — if instant, apply immediately
	if (NewTier.UpgradeTime <= 0.0f)
	{
		OnUpgradeComplete(NewMaterial);
		return true;
	}

	// Start timed upgrade
	bIsUpgrading = true;

	FTimerDelegate TimerDelegate;
	TimerDelegate.BindUObject(this, &UUWStructuralIntegrityComponent::OnUpgradeComplete, NewMaterial);

	GetWorld()->GetTimerManager().SetTimer(
		UpgradeTimerHandle,
		TimerDelegate,
		NewTier.UpgradeTime,
		false
	);

	UE_LOG(LogUWGameplay, Log, TEXT("UWStructuralIntegrity: %s upgrading to %d in %.1f seconds"),
		*GetOwner()->GetName(), static_cast<uint8>(NewMaterial), NewTier.UpgradeTime);

	return true;
}

float UUWStructuralIntegrityComponent::ApplyDamage(float Amount, FGameplayTag DamageType)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return 0.0f;
	}

	if (Amount <= 0.0f || CurrentHealth <= 0.0f)
	{
		return 0.0f;
	}

	const FUWMaterialTier Tier = GetMaterialTier();

	// Check resistances
	if (Tier.bFireResistant && DamageType.MatchesTag(FGameplayTag::RequestGameplayTag(FName("UW.Damage.Fire"))))
	{
		Amount *= 0.1f; // 90% reduction for fire-resistant materials
	}

	if (Tier.bExplosionResistant && DamageType.MatchesTag(FGameplayTag::RequestGameplayTag(FName("UW.Damage.Explosion"))))
	{
		Amount *= 0.25f; // 75% reduction for explosion-resistant materials
	}

	// Apply per-type damage multiplier
	if (DamageType.IsValid())
	{
		if (const float* Multiplier = Tier.DamageMultipliers.Find(DamageType))
		{
			Amount *= *Multiplier;
		}
	}

	const float ActualDamage = FMath::Min(Amount, CurrentHealth);
	CurrentHealth = FMath::Max(0.0f, CurrentHealth - ActualDamage);

	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWStructuralIntegrity: %s took %.1f damage (%.1f/%.1f HP)"),
		*GetOwner()->GetName(), ActualDamage, CurrentHealth, MaxHealth);

	// Destroyed
	if (CurrentHealth <= 0.0f)
	{
		UE_LOG(LogUWGameplay, Log, TEXT("UWStructuralIntegrity: %s destroyed by damage"), *GetOwner()->GetName());
		Collapse();
	}

	return ActualDamage;
}

void UUWStructuralIntegrityComponent::Repair(float Amount)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	if (Amount <= 0.0f)
	{
		return;
	}

	const float OldHealth = CurrentHealth;
	CurrentHealth = FMath::Min(CurrentHealth + Amount, MaxHealth);

	if (CurrentHealth != OldHealth)
	{
		OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

		UE_LOG(LogUWGameplay, Verbose, TEXT("UWStructuralIntegrity: %s repaired %.1f (%.1f/%.1f HP)"),
			*GetOwner()->GetName(), CurrentHealth - OldHealth, CurrentHealth, MaxHealth);
	}
}

FUWMaterialTier UUWStructuralIntegrityComponent::GetMaterialTier() const
{
	return GetMaterialTierFor(CurrentMaterial);
}

FUWMaterialTier UUWStructuralIntegrityComponent::GetMaterialTierFor(EUWBuildingMaterial Material) const
{
	for (const FUWMaterialTier& Tier : MaterialTiers)
	{
		if (Tier.Material == Material)
		{
			return Tier;
		}
	}

	// Return sensible default if not found
	FUWMaterialTier Default;
	Default.Material = Material;

	switch (Material)
	{
	case EUWBuildingMaterial::Twig:
		Default.MaxHealth = 50.0f;
		Default.DecayRate = 5.0f;
		break;
	case EUWBuildingMaterial::Wood:
		Default.MaxHealth = 200.0f;
		Default.DecayRate = 1.0f;
		Default.UpgradeTime = 2.0f;
		Default.UpgradeCost.Add(FName("Wood"), 30);
		break;
	case EUWBuildingMaterial::Stone:
		Default.MaxHealth = 500.0f;
		Default.DecayRate = 0.0f;
		Default.UpgradeTime = 5.0f;
		Default.UpgradeCost.Add(FName("Stone"), 30);
		Default.UpgradeCost.Add(FName("Wood"), 10);
		break;
	case EUWBuildingMaterial::Metal:
		Default.MaxHealth = 1000.0f;
		Default.DecayRate = 0.0f;
		Default.UpgradeTime = 10.0f;
		Default.UpgradeCost.Add(FName("Metal"), 20);
		Default.UpgradeCost.Add(FName("Stone"), 10);
		break;
	case EUWBuildingMaterial::Reinforced:
		Default.MaxHealth = 2000.0f;
		Default.DecayRate = 0.0f;
		Default.UpgradeTime = 20.0f;
		Default.bFireResistant = true;
		Default.bExplosionResistant = true;
		Default.UpgradeCost.Add(FName("Metal"), 50);
		Default.UpgradeCost.Add(FName("Stone"), 30);
		break;
	}

	return Default;
}

float UUWStructuralIntegrityComponent::GetHealthPercent() const
{
	if (MaxHealth <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(CurrentHealth / MaxHealth, 0.0f, 1.0f);
}

// ============================================================================
// Replication Callbacks
// ============================================================================

void UUWStructuralIntegrityComponent::OnRep_CurrentHealth()
{
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
}

void UUWStructuralIntegrityComponent::OnRep_CurrentMaterial()
{
	// Re-apply tier data on client when material changes
	const FUWMaterialTier Tier = GetMaterialTier();
	MaxHealth = Tier.MaxHealth;
	ApplyMeshOverride(Tier);
}

void UUWStructuralIntegrityComponent::OnRep_bIsStable()
{
	OnStabilityChanged.Broadcast(bIsStable);
}

// ============================================================================
// Private Helpers
// ============================================================================

int32 UUWStructuralIntegrityComponent::BFSDistanceToGround() const
{
	// BFS from this node through SupportingActors to find the shortest path to any grounded node.
	// Returns hop count, or -1 if no path exists.

	struct FBFSEntry
	{
		AActor* Actor;
		int32 Distance;
	};

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return -1;
	}

	TArray<FBFSEntry> Queue;
	TSet<AActor*> Visited;

	// Seed the queue with ourselves at distance 0
	Queue.Add({Owner, 0});
	Visited.Add(Owner);

	int32 QueueIndex = 0;
	while (QueueIndex < Queue.Num())
	{
		const FBFSEntry Current = Queue[QueueIndex++];

		// Depth limit
		if (Current.Distance > MaxBFSDepth)
		{
			continue;
		}

		UUWStructuralIntegrityComponent* CurrentComp = Current.Actor->FindComponentByClass<UUWStructuralIntegrityComponent>();
		if (!CurrentComp)
		{
			continue;
		}

		// Check if this node is grounded (and it's not us at distance 0, unless we ARE grounded)
		if (CurrentComp->bIsGrounded)
		{
			if (Current.Actor == Owner)
			{
				// We are grounded
				return 0;
			}
			return Current.Distance;
		}

		// Enqueue all supporting actors (going toward ground)
		for (const TWeakObjectPtr<AActor>& WeakSupporter : CurrentComp->SupportingActors)
		{
			AActor* Supporter = WeakSupporter.Get();
			if (Supporter && !Visited.Contains(Supporter))
			{
				Visited.Add(Supporter);
				Queue.Add({Supporter, Current.Distance + 1});
			}
		}
	}

	// No path to any grounded node
	return -1;
}

void UUWStructuralIntegrityComponent::CascadeCollapseToSupported(int32 HopOffset)
{
	// For each actor we support, remove ourselves from their supporting list
	// and trigger stability recalculation
	for (const TWeakObjectPtr<AActor>& WeakSupported : SupportedActors)
	{
		AActor* SupportedActor = WeakSupported.Get();
		if (!SupportedActor)
		{
			continue;
		}

		UUWStructuralIntegrityComponent* SupportedComp = SupportedActor->FindComponentByClass<UUWStructuralIntegrityComponent>();
		if (!SupportedComp)
		{
			continue;
		}

		// The support removal and stability check will happen in OnSupportRemoved
		SupportedComp->OnSupportRemoved();
	}
}

void UUWStructuralIntegrityComponent::CleanupStaleConnections()
{
	SupportingActors.RemoveAll([](const TWeakObjectPtr<AActor>& Weak)
	{
		return !Weak.IsValid();
	});

	SupportedActors.RemoveAll([](const TWeakObjectPtr<AActor>& Weak)
	{
		return !Weak.IsValid();
	});
}

void UUWStructuralIntegrityComponent::ApplyMaterialTierData(const FUWMaterialTier& Tier)
{
	MaxHealth = Tier.MaxHealth;

	// When upgrading, scale health proportionally
	if (CurrentHealth > MaxHealth)
	{
		CurrentHealth = MaxHealth;
	}

	ApplyMeshOverride(Tier);
}

void UUWStructuralIntegrityComponent::ApplyMeshOverride(const FUWMaterialTier& Tier)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	if (Tier.MeshOverride.IsNull())
	{
		return;
	}

	UStaticMesh* Mesh = Tier.MeshOverride.LoadSynchronous();
	if (!Mesh)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWStructuralIntegrity: Failed to load mesh override for %s"),
			*Owner->GetName());
		return;
	}

	// Find the first static mesh component on the owner and swap
	UStaticMeshComponent* MeshComp = Owner->FindComponentByClass<UStaticMeshComponent>();
	if (MeshComp)
	{
		MeshComp->SetStaticMesh(Mesh);
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWStructuralIntegrity: Applied mesh override to %s"),
			*Owner->GetName());
	}
}

void UUWStructuralIntegrityComponent::InitializeDefaultMaterialTiers()
{
	if (MaterialTiers.Num() > 0)
	{
		return;
	}

	// Twig
	{
		FUWMaterialTier Tier;
		Tier.Material = EUWBuildingMaterial::Twig;
		Tier.MaxHealth = 50.0f;
		Tier.DecayRate = 5.0f;
		Tier.UpgradeTime = 0.0f;
		MaterialTiers.Add(Tier);
	}

	// Wood
	{
		FUWMaterialTier Tier;
		Tier.Material = EUWBuildingMaterial::Wood;
		Tier.MaxHealth = 200.0f;
		Tier.DecayRate = 1.0f;
		Tier.UpgradeTime = 2.0f;
		Tier.UpgradeCost.Add(FName("Wood"), 30);
		MaterialTiers.Add(Tier);
	}

	// Stone
	{
		FUWMaterialTier Tier;
		Tier.Material = EUWBuildingMaterial::Stone;
		Tier.MaxHealth = 500.0f;
		Tier.DecayRate = 0.0f;
		Tier.UpgradeTime = 5.0f;
		Tier.UpgradeCost.Add(FName("Stone"), 30);
		Tier.UpgradeCost.Add(FName("Wood"), 10);
		MaterialTiers.Add(Tier);
	}

	// Metal
	{
		FUWMaterialTier Tier;
		Tier.Material = EUWBuildingMaterial::Metal;
		Tier.MaxHealth = 1000.0f;
		Tier.DecayRate = 0.0f;
		Tier.UpgradeTime = 10.0f;
		Tier.UpgradeCost.Add(FName("Metal"), 20);
		Tier.UpgradeCost.Add(FName("Stone"), 10);
		MaterialTiers.Add(Tier);
	}

	// Reinforced
	{
		FUWMaterialTier Tier;
		Tier.Material = EUWBuildingMaterial::Reinforced;
		Tier.MaxHealth = 2000.0f;
		Tier.DecayRate = 0.0f;
		Tier.UpgradeTime = 20.0f;
		Tier.bFireResistant = true;
		Tier.bExplosionResistant = true;
		Tier.UpgradeCost.Add(FName("Metal"), 50);
		Tier.UpgradeCost.Add(FName("Stone"), 30);
		MaterialTiers.Add(Tier);
	}
}

void UUWStructuralIntegrityComponent::OnUpgradeComplete(EUWBuildingMaterial NewMaterial)
{
	bIsUpgrading = false;

	const EUWBuildingMaterial OldMaterial = CurrentMaterial;
	CurrentMaterial = NewMaterial;

	const FUWMaterialTier NewTier = GetMaterialTier();

	// Scale health: keep same percentage, but set to new max
	const float HealthPercent = (MaxHealth > 0.0f) ? (CurrentHealth / MaxHealth) : 1.0f;
	MaxHealth = NewTier.MaxHealth;
	CurrentHealth = MaxHealth * HealthPercent;

	ApplyMaterialTierData(NewTier);

	OnMaterialUpgraded.Broadcast(OldMaterial, NewMaterial);
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

	UE_LOG(LogUWGameplay, Log, TEXT("UWStructuralIntegrity: %s upgraded from %d to %d (HP: %.0f/%.0f)"),
		*GetOwner()->GetName(), static_cast<uint8>(OldMaterial), static_cast<uint8>(NewMaterial),
		CurrentHealth, MaxHealth);
}
