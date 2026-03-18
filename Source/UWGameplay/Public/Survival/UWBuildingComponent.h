// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWBuildingComponent.generated.h"

class UTexture2D;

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

	UFUNCTION()
	void OnRep_bIsInBuildMode();

	/** Actors placed by this component (tracked for removal) */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> PlacedActors;
};
