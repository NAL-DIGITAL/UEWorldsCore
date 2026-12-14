// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "UWBreachableWall.generated.h"

class UDynamicMeshComponent;
class UStaticMesh;

/**
 * AUWBreachableWall - A wall the player can shoot to punch a WALKABLE hole through, at runtime.
 *
 * The breach is a runtime mesh boolean (Geometry Script Subtract) against a UDynamicMeshComponent.
 * Three independent "surfaces" are rebuilt by a single Breach() call, in this order:
 *   1. RENDER    - the dynamic mesh triangles (NotifyMeshUpdated rebuilds the render proxy).
 *   2. COLLISION - the component uses complex-as-simple collision, so the cut triangles ARE the
 *                  collision geometry. UpdateCollision() (async cook) re-bakes it after the cut.
 *   3. NAVMESH   - FNavigationSystem::UpdateComponentData() asks the nav system to re-generate the
 *                  nav data overlapping this wall, so AI can path through the new opening.
 *
 * WALKABLE, NOT A WINDOW: a hole that floats above the floor is a window nobody can step through.
 * Breach() therefore line-traces straight DOWN from the impact point to find the floor and stretches
 * the cutter box all the way down to it (falling back to the wall's bounds-bottom if no floor is hit),
 * so the bottom of every hole sits on walkable ground.
 *
 * NETWORKING (deterministic-event model): geometry is NOT replicated. The SERVER decides that a
 * breach happens (in ApplyDamage), derives a radius from the damage, and fans the CAUSE out via a
 * reliable NetMulticast (Multicast_Breach). Every client + the server then run the identical Breach()
 * locally and reproduce the exact same hole. This keeps bandwidth flat regardless of hole complexity.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWBreachableWall : public AUWPrimitive, public IUWDamageable
{
	GENERATED_BODY()

public:
	AUWBreachableWall();

	// ========== Components ==========

	/** The breachable surface. Complex-as-simple collision, so cut triangles act as collision. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UDynamicMeshComponent> WallMesh;

	// ========== Source ==========

	/** Authored wall art. Copied into WallMesh on BeginPlay (server AND clients).
	 *  NOTE: SourceModel LODs are unavailable at runtime, so the RenderData LOD is used — the
	 *  asset must have 'Allow CPUAccess' enabled at cook time for the copy to succeed in a build. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Breachable")
	TObjectPtr<UStaticMesh> SourceMesh;

	// ========== Breach tuning ==========

	/** Smallest breach radius (uu) regardless of how little damage was dealt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Breachable", meta = (ClampMin = "1.0"))
	float MinBreachRadius = 50.0f;

	/** Largest breach radius (uu) regardless of how much damage was dealt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Breachable", meta = (ClampMin = "1.0"))
	float MaxBreachRadius = 250.0f;

	/** BaseDamage is multiplied by this to derive the breach radius (then clamped to [Min,Max]). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Breachable", meta = (ClampMin = "0.0"))
	float DamageToRadiusScale = 0.5f;

	/** Depth of the cutter box along the wall normal (uu). Must exceed wall thickness to punch through. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Breachable", meta = (ClampMin = "1.0"))
	float WallPunchDepth = 200.0f;

	// ========== Breach API ==========

	/**
	 * Cut a walkable hole through the wall at the given world-space impact.
	 * Runs identically on server and every client (called via Multicast_Breach). Purely local geometry.
	 * @param ImpactPointWorld  world location of the hit on the wall
	 * @param ImpactNormalWorld world normal of the hit (points out of the wall toward the shooter)
	 * @param Radius            half-width of the hole along the wall (also the over-cut above the impact)
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Breachable")
	void Breach(const FVector& ImpactPointWorld, const FVector& ImpactNormalWorld, float Radius);

	/** Replicates the breach CAUSE so every machine reproduces the identical hole locally. */
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_Breach(FVector ImpactPoint, FVector ImpactNormal, float Radius);

	// ========== IUWDamageable ==========

	virtual float ApplyDamage_Implementation(const FUWDamageContext& Context) override;

protected:
	virtual void BeginPlay() override;

private:
	/** Copy SourceMesh into WallMesh and configure render/collision. Runs on server and clients. */
	void RebuildFromSource();
};
