// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Building/UWBuildingTypes.h"
#include "UWBuildingComponent.generated.h"

class UTexture2D;
class AUWBuildZone;
class UUWOwnershipComponent;
class UUWStructuralIntegrityComponent;

/**
 * Type of building piece.
 */
UENUM(BlueprintType)
enum class EUWBuildingPieceType : uint8
{
	Foundation,
	Wall,
	Floor,
	Ramp,
	Roof,
	Door,
	Window,
	Fence,
	Custom
};

/**
 * Definition of a single building piece in the catalog.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWBuildingPiece
{
	GENERATED_BODY()

	/** Actor class to spawn for this piece */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Building")
	TSubclassOf<AActor> PieceClass;

	/** Type of building piece */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Building")
	EUWBuildingPieceType Type = EUWBuildingPieceType::Foundation;

	/** Resource tag required to build this piece */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Building")
	FGameplayTag RequiredResourceTag;

	/** Number of resources required */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Building", meta = (ClampMin = "0"))
	int32 ResourceCost = 10;

	/** Display name for UI */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Building")
	FText DisplayName;

	/** Icon for UI */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Building")
	TObjectPtr<UTexture2D> Icon;
};

// Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPiecePlacedDelegate, AActor*, PlacedActor, EUWBuildingPieceType, PieceType);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPieceRemovedDelegate, AActor*, RemovedActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWBuildModeChangedDelegate, bool, bIsInBuildMode);

/**
 * Allows the owning player to place structures (walls, floors, foundations, roofs).
 * Handles piece selection, grid snapping, placement validation, and resource costs.
 *
 * Ownership integration: When bEnforceOwnership is true, placement checks
 * the enclosing AUWBuildZone for permission, and spawned actors receive a
 * UUWOwnershipComponent assigned to the placing player. Destruction also
 * requires Destroy-level permission on the target's UUWOwnershipComponent.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWBuildingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWBuildingComponent();

	// ========== Properties ==========

	/** Catalog of available building pieces */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Building")
	TArray<FUWBuildingPiece> BuildingPieces;

	/** Maximum distance for placement from the owner */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Building", meta = (ClampMin = "100.0"))
	float PlacementRange = 500.0f;

	/** Distance threshold for snapping to nearby structures */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Building", meta = (ClampMin = "1.0"))
	float SnapDistance = 50.0f;

	/** Whether to snap placement to a grid */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Building")
	bool bSnapToGrid = true;

	/** Grid cell size for snapping */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Building", meta = (ClampMin = "10.0", EditCondition = "bSnapToGrid"))
	float GridSize = 100.0f;

	/** Whether building requires resources */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Building")
	bool bRequireResources = true;

	/** Currently selected piece index (-1 = none) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Building")
	int32 SelectedPieceIndex = -1;

	/** Whether the owner is currently in build mode (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_bIsInBuildMode, BlueprintReadOnly, Category = "UW|Building")
	bool bIsInBuildMode = false;

	// ========== Ownership ==========

	/** When true, placement and destruction check UWBuildZone permissions and auto-attach UWOwnershipComponent */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Building|Ownership")
	bool bEnforceOwnership = false;

	// ========== Structural Integrity ==========

	/** Enable Valheim-style structural integrity. When enabled, pieces need support chains to ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Integrity")
	bool bEnableStructuralIntegrity = false;

	/** Default material for newly placed pieces */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Materials")
	EUWBuildingMaterial DefaultMaterial = EUWBuildingMaterial::Wood;

	/** Material tier data (editable per-instance). If empty, built-in defaults are used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Building|Materials")
	TArray<FUWMaterialTier> MaterialTiers;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWPiecePlacedDelegate OnPiecePlaced;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWPieceRemovedDelegate OnPieceRemoved;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWBuildModeChangedDelegate OnBuildModeChanged;

	// ========== Functions ==========

	/** Enter build mode */
	UFUNCTION(BlueprintCallable, Category = "UW|Building")
	void EnterBuildMode();

	/** Exit build mode */
	UFUNCTION(BlueprintCallable, Category = "UW|Building")
	void ExitBuildMode();

	/** Toggle build mode on/off */
	UFUNCTION(BlueprintCallable, Category = "UW|Building")
	void ToggleBuildMode();

	/** Select a building piece by index */
	UFUNCTION(BlueprintCallable, Category = "UW|Building")
	void SelectPiece(int32 Index);

	/** Select the next piece in the catalog */
	UFUNCTION(BlueprintCallable, Category = "UW|Building")
	void NextPiece();

	/** Select the previous piece in the catalog */
	UFUNCTION(BlueprintCallable, Category = "UW|Building")
	void PreviousPiece();

	/** Attempt to place the selected piece at the given location and rotation. Returns the spawned actor or nullptr. */
	UFUNCTION(BlueprintCallable, Category = "UW|Building")
	AActor* TryPlacePiece(FVector Location, FRotator Rotation);

	/** Check if a piece can be placed at the given location/rotation */
	UFUNCTION(BlueprintPure, Category = "UW|Building")
	bool CanPlaceAt(FVector Location, FRotator Rotation) const;

	/** Get the snapped preview transform for the current aim location */
	UFUNCTION(BlueprintPure, Category = "UW|Building")
	FTransform GetPreviewTransform() const;

	/** Remove a previously placed building piece */
	UFUNCTION(BlueprintCallable, Category = "UW|Building")
	bool RemovePiece(AActor* Target);

	/** Get the full catalog of available pieces */
	UFUNCTION(BlueprintPure, Category = "UW|Building")
	TArray<FUWBuildingPiece> GetAvailablePieces() const;

	// ========== Structural Integrity Functions ==========

	/** Attempt to upgrade a building piece to a new material tier. Returns true if upgrade started. */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Materials")
	bool TryUpgradePiece(AActor* BuildingPiece, EUWBuildingMaterial NewMaterial);

	/** Check if a placement location has valid structural support (ground contact or adjacent piece) */
	UFUNCTION(BlueprintPure, Category = "UW Building|Integrity")
	bool HasStructuralSupport(FVector Location) const;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Snap a world location to the grid */
	FVector SnapToGrid(FVector Location) const;

	/** Trace from the owner's camera to find placement location */
	bool TracePlacementLocation(FVector& OutLocation, FVector& OutNormal) const;

	/** Check if placement is obstructed via a box overlap test */
	bool IsPlacementObstructed(FVector Location, FRotator Rotation) const;

	/** Check if the owner has enough resources for the selected piece */
	bool HasRequiredResources() const;

	/** Deduct resources from the owner for the selected piece */
	bool DeductResources();

	/** Check if the owning player has build permission at the given location (via UWBuildZone) */
	bool HasBuildZonePermission(FVector Location) const;

	/** Check if the owning player has destroy permission on the target actor */
	bool HasDestroyPermission(AActor* Target) const;

	/** Get the owning player's unique net ID for ownership assignment */
	FUniqueNetIdRepl GetOwningPlayerID() const;

	/** Attach a UUWOwnershipComponent to the given actor and assign ownership */
	void AttachOwnership(AActor* SpawnedActor);

	/** Attach a UWStructuralIntegrityComponent to the spawned actor and configure it */
	void AttachStructuralIntegrity(AActor* SpawnedActor, FVector PlacementLocation);

	/** Check if the given location has ground below (for structural integrity validation) */
	bool TraceForGround(FVector Location) const;

	/** Find nearby building pieces with structural integrity components */
	bool HasNearbyStructuralSupport(FVector Location) const;

	UFUNCTION()
	void OnRep_bIsInBuildMode();

	/** Actors placed by this component (tracked for removal) */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> PlacedActors;
};
