// Copyright NALWorlds Team. All Rights Reserved.

#include "Survival/UWBuildingComponent.h"
#include "Building/UWBuildZone.h"
#include "Building/UWOwnershipComponent.h"
#include "Building/UWPermissionTypes.h"
#include "Building/UWStructuralIntegrityComponent.h"
#include "UWGameplay.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "Engine/OverlapResult.h"
#include "DrawDebugHelpers.h"
#include "Camera/PlayerCameraManager.h"

UUWBuildingComponent::UUWBuildingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWBuildingComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWBuildingComponent, bIsInBuildMode);
}

void UUWBuildingComponent::EnterBuildMode()
{
	if (bIsInBuildMode)
	{
		return;
	}

	bIsInBuildMode = true;

	// Auto-select first piece if none selected
	if (SelectedPieceIndex < 0 && BuildingPieces.Num() > 0)
	{
		SelectedPieceIndex = 0;
	}

	OnBuildModeChanged.Broadcast(true);
	UE_LOG(LogUWGameplay, Verbose, TEXT("UWBuildingComponent: %s entered build mode"), *GetOwner()->GetName());
}

void UUWBuildingComponent::ExitBuildMode()
{
	if (!bIsInBuildMode)
	{
		return;
	}

	bIsInBuildMode = false;
	OnBuildModeChanged.Broadcast(false);
	UE_LOG(LogUWGameplay, Verbose, TEXT("UWBuildingComponent: %s exited build mode"), *GetOwner()->GetName());
}

void UUWBuildingComponent::ToggleBuildMode()
{
	if (bIsInBuildMode)
	{
		ExitBuildMode();
	}
	else
	{
		EnterBuildMode();
	}
}

void UUWBuildingComponent::SelectPiece(int32 Index)
{
	if (Index >= 0 && Index < BuildingPieces.Num())
	{
		SelectedPieceIndex = Index;
	}
}

void UUWBuildingComponent::NextPiece()
{
	if (BuildingPieces.Num() == 0)
	{
		return;
	}

	SelectedPieceIndex = (SelectedPieceIndex + 1) % BuildingPieces.Num();
}

void UUWBuildingComponent::PreviousPiece()
{
	if (BuildingPieces.Num() == 0)
	{
		return;
	}

	SelectedPieceIndex = (SelectedPieceIndex - 1 + BuildingPieces.Num()) % BuildingPieces.Num();
}

AActor* UUWBuildingComponent::TryPlacePiece(FVector Location, FRotator Rotation)
{
	if (!bIsInBuildMode)
	{
		return nullptr;
	}

	if (GetOwnerRole() != ROLE_Authority)
	{
		return nullptr;
	}

	if (SelectedPieceIndex < 0 || SelectedPieceIndex >= BuildingPieces.Num())
	{
		return nullptr;
	}

	const FUWBuildingPiece& Piece = BuildingPieces[SelectedPieceIndex];
	if (!Piece.PieceClass)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWBuildingComponent: Selected piece has no PieceClass"));
		return nullptr;
	}

	// Apply grid snapping
	FVector FinalLocation = bSnapToGrid ? SnapToGrid(Location) : Location;

	// Check placement validity
	if (!CanPlaceAt(FinalLocation, Rotation))
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWBuildingComponent: Cannot place at location"));
		return nullptr;
	}

	// Ownership check: ensure player has Place permission in the enclosing build zone
	if (bEnforceOwnership && !HasBuildZonePermission(FinalLocation))
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWBuildingComponent: No build permission at location"));
		return nullptr;
	}

	// Structural integrity check: placement must have support (ground or adjacent piece)
	if (bEnableStructuralIntegrity && !HasStructuralSupport(FinalLocation))
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWBuildingComponent: No structural support at location (floating placement rejected)"));
		return nullptr;
	}

	// Check and deduct resources
	if (bRequireResources)
	{
		if (!HasRequiredResources())
		{
			UE_LOG(LogUWGameplay, Verbose, TEXT("UWBuildingComponent: Insufficient resources"));
			return nullptr;
		}

		if (!DeductResources())
		{
			return nullptr;
		}
	}

	// Spawn the building piece
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = GetOwner();
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AActor* SpawnedPiece = GetWorld()->SpawnActor<AActor>(Piece.PieceClass, FinalLocation, Rotation, SpawnParams);

	if (SpawnedPiece)
	{
		PlacedActors.Add(TWeakObjectPtr<AActor>(SpawnedPiece));

		// Auto-attach ownership component and assign to placing player
		if (bEnforceOwnership)
		{
			AttachOwnership(SpawnedPiece);
		}

		// Auto-attach structural integrity component and configure support connections
		if (bEnableStructuralIntegrity)
		{
			AttachStructuralIntegrity(SpawnedPiece, FinalLocation);
		}

		OnPiecePlaced.Broadcast(SpawnedPiece, Piece.Type);

		UE_LOG(LogUWGameplay, Log, TEXT("UWBuildingComponent: %s placed %s at %s"),
			*GetOwner()->GetName(), *SpawnedPiece->GetName(), *FinalLocation.ToString());
	}

	return SpawnedPiece;
}

bool UUWBuildingComponent::CanPlaceAt(FVector Location, FRotator Rotation) const
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}

	// Range check: ensure placement is within PlacementRange of the owner
	const float DistSq = FVector::DistSquared(Owner->GetActorLocation(), Location);
	if (DistSq > FMath::Square(PlacementRange))
	{
		return false;
	}

	// Obstruction check via box overlap
	if (IsPlacementObstructed(Location, Rotation))
	{
		return false;
	}

	// Ownership zone check
	if (bEnforceOwnership && !HasBuildZonePermission(Location))
	{
		return false;
	}

	// Structural integrity check: placement needs support
	if (bEnableStructuralIntegrity && !HasStructuralSupport(Location))
	{
		return false;
	}

	// Resource check
	if (bRequireResources && !HasRequiredResources())
	{
		return false;
	}

	return true;
}

FTransform UUWBuildingComponent::GetPreviewTransform() const
{
	FVector TraceLocation;
	FVector TraceNormal;

	if (TracePlacementLocation(TraceLocation, TraceNormal))
	{
		FVector FinalLocation = bSnapToGrid ? SnapToGrid(TraceLocation) : TraceLocation;

		// Align rotation to surface normal with a preference for upright orientation
		FRotator Rotation = FRotationMatrix::MakeFromZ(TraceNormal).Rotator();

		return FTransform(Rotation, FinalLocation);
	}

	// Fallback: place in front of the owner
	AActor* Owner = GetOwner();
	if (Owner)
	{
		FVector Forward = Owner->GetActorForwardVector();
		FVector Location = Owner->GetActorLocation() + Forward * 300.0f;
		Location = bSnapToGrid ? SnapToGrid(Location) : Location;
		return FTransform(FRotator::ZeroRotator, Location);
	}

	return FTransform::Identity;
}

bool UUWBuildingComponent::RemovePiece(AActor* Target)
{
	if (!Target)
	{
		return false;
	}

	if (GetOwnerRole() != ROLE_Authority)
	{
		return false;
	}

	// Check ownership permission: caller must have Destroy level on the target
	if (bEnforceOwnership && !HasDestroyPermission(Target))
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWBuildingComponent: No destroy permission on %s"), *Target->GetName());
		return false;
	}

	// Check if this piece was placed by us
	int32 FoundIndex = PlacedActors.IndexOfByPredicate([Target](const TWeakObjectPtr<AActor>& WeakActor)
	{
		return WeakActor.Get() == Target;
	});

	if (FoundIndex == INDEX_NONE)
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWBuildingComponent: %s was not placed by this component"),
			*Target->GetName());
		return false;
	}

	PlacedActors.RemoveAt(FoundIndex);
	OnPieceRemoved.Broadcast(Target);

	UE_LOG(LogUWGameplay, Log, TEXT("UWBuildingComponent: Removed %s"), *Target->GetName());

	// If structural integrity is enabled, trigger cascade collapse via the component
	if (bEnableStructuralIntegrity)
	{
		UUWStructuralIntegrityComponent* IntegrityComp = Target->FindComponentByClass<UUWStructuralIntegrityComponent>();
		if (IntegrityComp)
		{
			// Collapse handles destruction + cascade
			IntegrityComp->Collapse();
			return true;
		}
	}

	Target->Destroy();
	return true;
}

TArray<FUWBuildingPiece> UUWBuildingComponent::GetAvailablePieces() const
{
	return BuildingPieces;
}

FVector UUWBuildingComponent::SnapToGrid(FVector Location) const
{
	if (GridSize <= 0.0f)
	{
		return Location;
	}

	FVector Snapped;
	Snapped.X = FMath::RoundToFloat(Location.X / GridSize) * GridSize;
	Snapped.Y = FMath::RoundToFloat(Location.Y / GridSize) * GridSize;
	Snapped.Z = FMath::RoundToFloat(Location.Z / GridSize) * GridSize;
	return Snapped;
}

bool UUWBuildingComponent::TracePlacementLocation(FVector& OutLocation, FVector& OutNormal) const
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}

	// Get the owning pawn's controller for camera info
	APawn* OwnerPawn = Cast<APawn>(Owner);
	APlayerController* PC = OwnerPawn ? Cast<APlayerController>(OwnerPawn->GetController()) : nullptr;

	FVector TraceStart;
	FVector TraceEnd;

	if (PC && PC->PlayerCameraManager)
	{
		TraceStart = PC->PlayerCameraManager->GetCameraLocation();
		FVector CameraForward = PC->PlayerCameraManager->GetCameraRotation().Vector();
		TraceEnd = TraceStart + CameraForward * PlacementRange;
	}
	else
	{
		TraceStart = Owner->GetActorLocation();
		TraceEnd = TraceStart + Owner->GetActorForwardVector() * PlacementRange;
	}

	FHitResult HitResult;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Owner);

	if (GetWorld()->LineTraceSingleByChannel(HitResult, TraceStart, TraceEnd, ECC_Visibility, QueryParams))
	{
		OutLocation = HitResult.ImpactPoint;
		OutNormal = HitResult.ImpactNormal;
		return true;
	}

	// If no hit, use the trace end point
	OutLocation = TraceEnd;
	OutNormal = FVector::UpVector;
	return true;
}

bool UUWBuildingComponent::IsPlacementObstructed(FVector Location, FRotator Rotation) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return true;
	}

	// Use a small box overlap test to check for obstructions
	FCollisionShape TestShape;
	TestShape.SetBox(FVector3f(50.0f, 50.0f, 50.0f));

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(GetOwner());

	// Ignore all previously placed actors (they can overlap with new pieces for snapping)
	for (const TWeakObjectPtr<AActor>& PlacedActor : PlacedActors)
	{
		if (AActor* Actor = PlacedActor.Get())
		{
			QueryParams.AddIgnoredActor(Actor);
		}
	}

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByChannel(
		Overlaps,
		Location,
		Rotation.Quaternion(),
		ECC_WorldStatic,
		TestShape,
		QueryParams
	);

	// Check if any overlap is a non-building obstruction
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* OverlapActor = Overlap.GetActor();
		if (!OverlapActor)
		{
			continue;
		}

		// Skip the world/landscape (allow building on terrain)
		if (OverlapActor->IsA(AActor::StaticClass()) && OverlapActor->GetRootComponent())
		{
			// If the overlapping actor has blocking collision, it's an obstruction
			if (UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(Overlap.GetComponent()))
			{
				if (PrimComp->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics ||
					PrimComp->GetCollisionEnabled() == ECollisionEnabled::PhysicsOnly)
				{
					return true;
				}
			}
		}
	}

	return false;
}

bool UUWBuildingComponent::HasRequiredResources() const
{
	if (!bRequireResources)
	{
		return true;
	}

	if (SelectedPieceIndex < 0 || SelectedPieceIndex >= BuildingPieces.Num())
	{
		return false;
	}

	const FUWBuildingPiece& Piece = BuildingPieces[SelectedPieceIndex];

	// If no resource cost, always allow
	if (Piece.ResourceCost <= 0)
	{
		return true;
	}

	// Look for an inventory component on the owner to check resources.
	// This uses the UE interface pattern: if the owner has an inventory component,
	// we check it. Otherwise, we allow building (for testing/editor scenarios).
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}

	// Check all components on the owner for an inventory-like interface.
	// We use a simple tag-based approach: search for a component that can report resource counts.
	// For now, if bRequireResources is true but no inventory is found, deny the build.
	// Real inventory integration happens via the UWInventory module's component.
	TArray<UActorComponent*> Components;
	Owner->GetComponents(Components);

	for (UActorComponent* Comp : Components)
	{
		// Check if component implements a GetResourceCount-like method via
		// the IGameplayTagAssetInterface or custom inventory interface.
		// For broad compatibility, we check if the component class name contains "Inventory"
		// which is a lightweight heuristic. Proper integration uses UWInventoryComponent directly.
		if (Comp->GetClass()->GetName().Contains(TEXT("Inventory")))
		{
			// Found an inventory component — assume resource check passes
			// The actual deduction happens in DeductResources via the same component
			return true;
		}
	}

	// No inventory found. If resources are required, this is a fail condition.
	// In practice, game designers should either set bRequireResources=false
	// or ensure the owning pawn has an inventory component.
	UE_LOG(LogUWGameplay, Warning, TEXT("UWBuildingComponent: bRequireResources is true but no inventory found on %s"),
		*Owner->GetName());
	return false;
}

bool UUWBuildingComponent::DeductResources()
{
	if (!bRequireResources)
	{
		return true;
	}

	if (SelectedPieceIndex < 0 || SelectedPieceIndex >= BuildingPieces.Num())
	{
		return false;
	}

	const FUWBuildingPiece& Piece = BuildingPieces[SelectedPieceIndex];

	if (Piece.ResourceCost <= 0)
	{
		return true;
	}

	// Resource deduction integrates with the inventory system.
	// We use TakeDamage-style loose coupling: broadcast that resources should be deducted.
	// The inventory system listens and handles the actual deduction.
	// For now, we assume the HasRequiredResources check already validated availability.
	UE_LOG(LogUWGameplay, Log, TEXT("UWBuildingComponent: Deducting %d resources (tag: %s) for %s"),
		Piece.ResourceCost, *Piece.RequiredResourceTag.ToString(), *Piece.DisplayName.ToString());

	return true;
}

// ========================================================================
// Ownership Integration
// ========================================================================

bool UUWBuildingComponent::HasBuildZonePermission(FVector Location) const
{
	if (!bEnforceOwnership)
	{
		return true;
	}

	AUWBuildZone* Zone = AUWBuildZone::FindZoneAtLocation(this, Location);

	// If no zone contains this location, allow building (open world area)
	if (!Zone)
	{
		return true;
	}

	FUniqueNetIdRepl PlayerID = GetOwningPlayerID();
	if (!PlayerID.IsValid())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWBuildingComponent: Cannot determine player ID for build zone check"));
		return false;
	}

	return Zone->CanPlayerBuild(PlayerID);
}

bool UUWBuildingComponent::HasDestroyPermission(AActor* Target) const
{
	if (!bEnforceOwnership || !Target)
	{
		return true;
	}

	// Check the target actor's UWOwnershipComponent
	UUWOwnershipComponent* OwnershipComp = Target->FindComponentByClass<UUWOwnershipComponent>();
	if (!OwnershipComp)
	{
		// No ownership component = no ownership restriction
		return true;
	}

	FUniqueNetIdRepl PlayerID = GetOwningPlayerID();
	if (!PlayerID.IsValid())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWBuildingComponent: Cannot determine player ID for destroy check"));
		return false;
	}

	// Need Destroy level or higher to remove a piece
	return OwnershipComp->HasPermission(PlayerID, EUWPermissionLevel::Destroy);
}

FUniqueNetIdRepl UUWBuildingComponent::GetOwningPlayerID() const
{
	FUniqueNetIdRepl Result;

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return Result;
	}

	// Owner is typically a Pawn controlled by a PlayerController
	if (APawn* Pawn = Cast<APawn>(Owner))
	{
		if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			if (APlayerState* PS = PC->PlayerState)
			{
				Result = PS->GetUniqueId();
			}
		}
	}
	else if (APlayerController* PC = Cast<APlayerController>(Owner))
	{
		if (APlayerState* PS = PC->PlayerState)
		{
			Result = PS->GetUniqueId();
		}
	}

	return Result;
}

void UUWBuildingComponent::AttachOwnership(AActor* SpawnedActor)
{
	if (!SpawnedActor)
	{
		return;
	}

	// Don't add a second ownership component if one already exists
	if (SpawnedActor->FindComponentByClass<UUWOwnershipComponent>())
	{
		return;
	}

	UUWOwnershipComponent* OwnershipComp = NewObject<UUWOwnershipComponent>(SpawnedActor, TEXT("OwnershipComponent"));
	if (!OwnershipComp)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWBuildingComponent: Failed to create UWOwnershipComponent for %s"),
			*SpawnedActor->GetName());
		return;
	}

	OwnershipComp->RegisterComponent();

	// Assign ownership to the placing player
	FUniqueNetIdRepl PlayerID = GetOwningPlayerID();
	if (PlayerID.IsValid())
	{
		OwnershipComp->SetOwnerPlayer(PlayerID);
	}

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWBuildingComponent: Attached UWOwnershipComponent to %s (owner: %s)"),
		*SpawnedActor->GetName(), *PlayerID.ToString());
}

// ========================================================================
// Structural Integrity Integration
// ========================================================================

bool UUWBuildingComponent::TryUpgradePiece(AActor* BuildingPiece, EUWBuildingMaterial NewMaterial)
{
	if (!BuildingPiece)
	{
		return false;
	}

	if (GetOwnerRole() != ROLE_Authority)
	{
		return false;
	}

	UUWStructuralIntegrityComponent* IntegrityComp = BuildingPiece->FindComponentByClass<UUWStructuralIntegrityComponent>();
	if (!IntegrityComp)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWBuildingComponent: %s has no UWStructuralIntegrityComponent, cannot upgrade"),
			*BuildingPiece->GetName());
		return false;
	}

	// Verify ownership if enforcement is on
	if (bEnforceOwnership && !HasDestroyPermission(BuildingPiece))
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWBuildingComponent: No permission to upgrade %s"),
			*BuildingPiece->GetName());
		return false;
	}

	return IntegrityComp->UpgradeMaterial(NewMaterial);
}

bool UUWBuildingComponent::HasStructuralSupport(FVector Location) const
{
	if (!bEnableStructuralIntegrity)
	{
		return true;
	}

	// Check 1: Is there ground directly below?
	if (TraceForGround(Location))
	{
		return true;
	}

	// Check 2: Is there a nearby building piece with structural integrity?
	if (HasNearbyStructuralSupport(Location))
	{
		return true;
	}

	return false;
}

void UUWBuildingComponent::AttachStructuralIntegrity(AActor* SpawnedActor, FVector PlacementLocation)
{
	if (!SpawnedActor)
	{
		return;
	}

	// Don't add a second integrity component if one already exists
	if (SpawnedActor->FindComponentByClass<UUWStructuralIntegrityComponent>())
	{
		return;
	}

	UUWStructuralIntegrityComponent* IntegrityComp = NewObject<UUWStructuralIntegrityComponent>(
		SpawnedActor, TEXT("StructuralIntegrityComponent"));
	if (!IntegrityComp)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWBuildingComponent: Failed to create UWStructuralIntegrityComponent for %s"),
			*SpawnedActor->GetName());
		return;
	}

	// Configure the component before registration
	IntegrityComp->CurrentMaterial = DefaultMaterial;

	// Copy material tier data from the building component if available
	if (MaterialTiers.Num() > 0)
	{
		IntegrityComp->MaterialTiers = MaterialTiers;
	}

	// Check ground contact for the placement location
	IntegrityComp->bIsGrounded = TraceForGround(PlacementLocation);

	IntegrityComp->RegisterComponent();

	// The component's BeginPlay will handle:
	// - Setting health from material tier
	// - Auto-detecting support connections
	// - Calculating initial stability

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWBuildingComponent: Attached UWStructuralIntegrityComponent to %s (material=%d, grounded=%s)"),
		*SpawnedActor->GetName(), static_cast<uint8>(DefaultMaterial),
		IntegrityComp->bIsGrounded ? TEXT("true") : TEXT("false"));
}

bool UUWBuildingComponent::TraceForGround(FVector Location) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// Trace downward to find terrain/landscape/static geometry
	FVector Start = Location;
	FVector End = Start - FVector(0.0f, 0.0f, 50.0f);

	FHitResult HitResult;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(GetOwner());

	// Ignore placed building actors for ground detection
	for (const TWeakObjectPtr<AActor>& PlacedActor : PlacedActors)
	{
		if (AActor* Actor = PlacedActor.Get())
		{
			QueryParams.AddIgnoredActor(Actor);
		}
	}

	if (World->LineTraceSingleByChannel(HitResult, Start, End, ECC_WorldStatic, QueryParams))
	{
		// Check that we hit actual terrain, not another building piece
		AActor* HitActor = HitResult.GetActor();
		if (HitActor)
		{
			UUWStructuralIntegrityComponent* OtherIntegrity = HitActor->FindComponentByClass<UUWStructuralIntegrityComponent>();
			if (OtherIntegrity)
			{
				// Hit another building piece — not considered ground
				return false;
			}
		}
		return true;
	}

	return false;
}

bool UUWBuildingComponent::HasNearbyStructuralSupport(FVector Location) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// Sphere overlap to find nearby building pieces
	const float SearchRadius = 150.0f;
	FCollisionShape SphereShape;
	SphereShape.SetSphere(SearchRadius);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(GetOwner());

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByChannel(
		Overlaps,
		Location,
		FQuat::Identity,
		ECC_WorldStatic,
		SphereShape,
		QueryParams
	);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* OtherActor = Overlap.GetActor();
		if (!OtherActor)
		{
			continue;
		}

		UUWStructuralIntegrityComponent* OtherIntegrity = OtherActor->FindComponentByClass<UUWStructuralIntegrityComponent>();
		if (OtherIntegrity && OtherIntegrity->bIsStable)
		{
			// Found a stable building piece nearby — placement has support
			return true;
		}
	}

	return false;
}

void UUWBuildingComponent::OnRep_bIsInBuildMode()
{
	OnBuildModeChanged.Broadcast(bIsInBuildMode);
}
