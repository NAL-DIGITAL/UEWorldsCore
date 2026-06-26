// Copyright NALWorlds Team. All Rights Reserved.
//
// Generic placement component: ghost preview + snap-to-surface + tag-driven rules.
//
// Pattern derived from ByTalent/TalentCore/Player/TCSceneObjectMovement (Serinc, 2024).
// Decoupled from archviz-specific ATCBaseSceneObject hierarchy — works on any AActor
// with at least one UStaticMeshComponent.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "GameplayTagContainer.h"
#include "UWPlacementComponent.generated.h"

class UUWInteractionInstigatorComponent;
class UUWInteractionTargetComponent;
class UUWPlacementRules;
class UStaticMeshComponent;

/**
 * Add to a pawn that has a UUWInteractionInstigatorComponent. When the player
 * begins interaction with an actor that:
 *   - has a UUWInteractionTargetComponent
 *   - whose tags satisfy a UUWPlacementRules rule for the surface beneath the cursor
 * a ghost preview spawns and follows the cursor with snap-to-surface behavior.
 *
 * Releasing the interaction (TryFinishInteraction) commits the move.
 *
 * Configure expected behavior via Project Settings → UWWorlds → Placement Rules.
 */
UCLASS(ClassGroup=(UW), meta=(BlueprintSpawnableComponent))
class UWCREATOR_API UUWPlacementComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWPlacementComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "UW|Placement")
	bool BeginPlacement(AActor* InTargetActor);

	UFUNCTION(BlueprintCallable, Category = "UW|Placement")
	void CancelPlacement();

	UFUNCTION(BlueprintCallable, Category = "UW|Placement")
	bool CommitPlacement();

	UFUNCTION(BlueprintCallable, Category = "UW|Placement")
	void AddYawRotation(float InDeltaYawDegrees);

	UFUNCTION(BlueprintPure, Category = "UW|Placement")
	bool IsPlacing() const { return TargetActor != nullptr && GhostActor != nullptr; }

	UFUNCTION(BlueprintPure, Category = "UW|Placement")
	AActor* GetTargetActor() const { return TargetActor; }

	UFUNCTION(BlueprintPure, Category = "UW|Placement")
	AActor* GetGhostActor() const { return GhostActor; }

	/** Tag describing what kind of object the placement target represents. */
	UFUNCTION(BlueprintCallable, Category = "UW|Placement")
	void SetObjectTag(FGameplayTag InTag) { ObjectTag = InTag; }

protected:
	/** Wired to UUWInteractionInstigatorComponent on the owner. */
	UFUNCTION()
	void HandleInteractionStart(UUWInteractionTargetComponent* InTarget);

	UFUNCTION()
	void HandleInteractionFinish(UUWInteractionTargetComponent* InTarget);

	/** Spawns a movable, mostly transparent copy of TargetActor at the same transform. */
	void SpawnGhost();
	void DestroyGhost();

	/** True if ghost is currently overlapping any non-surface actor. */
	bool IsGhostBlocked() const;

	/** Trace from camera through cursor to find a surface; queries placement rules. */
	bool TraceCursor(FHitResult& OutHit) const;

	/** Once a hit is found, resolve target transform from placement rules. */
	bool ResolvePlacement(const FHitResult& Hit, FVector& OutLocation, FQuat& OutRotation) const;

	UPROPERTY(EditAnywhere, Category = "UW|Placement|Config")
	float TraceDistance = 5000.f;

	UPROPERTY(EditAnywhere, Category = "UW|Placement|Config")
	float MovementInterpSpeed = 10.f;

	UPROPERTY(EditAnywhere, Category = "UW|Placement|Config")
	float YawSnapDegrees = 5.f;

	UPROPERTY(EditAnywhere, Category = "UW|Placement|Config")
	TEnumAsByte<ECollisionChannel> SurfaceTraceChannel = ECC_WorldStatic;

	/** Material to apply to ghost mesh. If null, falls back to source materials with translucent override. */
	UPROPERTY(EditAnywhere, Category = "UW|Placement|Config")
	TSoftObjectPtr<UMaterialInterface> GhostMaterial;

	UPROPERTY(EditAnywhere, Category = "UW|Placement|Config")
	int32 GhostStencilValue = 32;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "UW|Placement")
	FGameplayTag ObjectTag;

	UPROPERTY(Transient)
	TObjectPtr<AActor> TargetActor;

	UPROPERTY(Transient)
	TObjectPtr<AActor> GhostActor;

	UPROPERTY(Transient)
	TObjectPtr<const UUWPlacementRules> CachedRules;

	UPROPERTY(Transient)
	TObjectPtr<UUWInteractionInstigatorComponent> BoundInstigator;

	FVector DesiredLocation = FVector::ZeroVector;
	FQuat DesiredRotation = FQuat::Identity;
	float AccumulatedYaw = 0.f;

	bool bRotationDirty = false;
};
