// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWCollapsibleStructure.generated.h"

class UGeometryCollectionComponent;

/**
 * UWCollapsibleStructure - A building that stays standing until a support is destroyed,
 * then collapses under Chaos physics via strain. Uses native Chaos Geometry Collection
 * (no NVIDIA Blast).
 *
 * ===== Anchored-until-strained model =====
 * The building is authored as a fractured Geometry Collection asset (assigned to the
 * Structure component's RestCollection in the editor / Blueprint). The asset's clusters
 * are ANCHORED (via initial dynamic state Static/Kinematic, or SetAnchoredByBox at the
 * base) so the structure rests motionless and bears no gravity. When TriggerCollapse runs,
 * we RemoveAllAnchors() to release the building, then ApplyExternalStrain() so anchored
 * clusters near the destroyed support break free and fall under gravity.
 *
 * ===== Chaos has NO load-bearing knowledge =====
 * Chaos does not model structural integrity — it does not know that pillar X holds up
 * roof Y. We FAKE structural integrity through the Signal System: a support primitive
 * (e.g. an AUWDestructibleObject pillar) is wired into this structure's ConnectedPrimitives.
 * When that support is destroyed it emits a "Destroyed" (or "Breached") signal; we receive
 * it in ReceiveSignal() and trigger the collapse at the signal's Location. So the gameplay
 * loop "destroy the support pillar -> building collapses" works entirely via existing
 * signal wiring — no custom load-graph required.
 *
 * ===== Networking (cosmetic) =====
 * The CAUSE is replicated, not the debris. The server decides to collapse, replicates the
 * one-shot bCollapsed guard, and multicasts Multicast_Collapse so every client + the server
 * re-simulates the strain locally. Debris fragment positions WILL diverge between clients
 * because Chaos is not deterministic across machines — this is acceptable; the collapse is
 * purely cosmetic. Late-joiners receive bCollapsed via OnRep and collapse the structure to
 * an inert state so it does not appear standing.
 *
 * ===== Geometry Collection ASSET perf guidance (asset config, not code) =====
 * These are configured on the Geometry Collection asset / component in the editor, not here:
 *   - Cap awake rigid bodies to ~200 (cluster the asset so the whole building is a handful
 *     of generation-1 clusters; avoid thousands of leaf fragments waking at once).
 *   - Use convex-hull (not per-poly) collision on fragments to keep narrow-phase cheap.
 *   - Enable mass-based debris removal / fade so small chips despawn after settling.
 *   - Cap the cluster hierarchy at ~generation 2 so a single collapse cannot cascade into
 *     an unbounded number of simulated islands.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWCollapsibleStructure : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWCollapsibleStructure();

	// ========== Components ==========

	/** The fractured building. RestCollection is assigned per-instance in the editor/Blueprint
	 *  (do NOT hardcode an asset). Authored with anchored clusters so it rests standing. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UGeometryCollectionComponent> Structure;

	// ========== Collapse tuning ==========

	/** Strain magnitude applied to break clusters when collapse is triggered.
	 *  Should exceed the asset's per-cluster damage threshold for clusters to break. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Collapsible", meta = (ClampMin = "0.0"))
	float CollapseStrain = 50000.0f;

	/** Radius (cm) around the destroyed support within which strain is applied. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Collapsible", meta = (ClampMin = "0.0"))
	float CollapseRadius = 500.0f;

	/** One-shot guard — true once the structure has collapsed. Replicated so late-joiners
	 *  know it already fell. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_bCollapsed, Category = "UW Collapsible")
	bool bCollapsed = false;

	/** Has the structure collapsed? */
	UFUNCTION(BlueprintPure, Category = "UW Collapsible")
	bool IsCollapsed() const { return bCollapsed; }

	// ========== Collapse control ==========

	/**
	 * Trigger the collapse. Server-authoritative: on a client this is a no-op (the collapse is
	 * driven by the server, which receives the support's "Destroyed" signal authoritatively).
	 * Releases the anchors and applies radial strain so clusters near OriginWorld break free
	 * and fall under gravity.
	 *
	 * @param OriginWorld World-space point the collapse radiates from (the destroyed support).
	 * @param Radius      Radius (cm) within which to apply strain.
	 * @param Strain      Strain magnitude to apply to break clusters.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Collapsible")
	void TriggerCollapse(const FVector& OriginWorld, float Radius, float Strain);

	// ========== Signals ==========

	/** Receives signals from connected supports. A "Destroyed" or "Breached" signal from a
	 *  connected support primitive triggers the collapse at that signal's Location. */
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Replicated collapse notification — re-simulates the strain locally on every client + the
	 *  server so each machine collapses its own copy. Debris diverges between machines (cosmetic). */
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_Collapse(FVector Origin, float Radius, float Strain);

	/** Late-joiner fallback: when bCollapsed replicates true and we have not collapsed locally
	 *  yet (we missed the multicast), collapse the structure so it does not appear standing. */
	UFUNCTION()
	void OnRep_bCollapsed();

	/** Blueprint hook fired when the structure collapses (runs on server + all clients). */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Collapsible", meta = (DisplayName = "On Collapsed"))
	void K2_OnCollapsed(const FVector& Origin);

private:
	/** Apply the actual Chaos strain locally. Idempotent via bLocalCollapseApplied so the
	 *  multicast and OnRep paths cannot double-apply. */
	void ApplyCollapsePhysics(const FVector& Origin, float Radius, float Strain);

	/** Local guard so collapse physics is applied at most once per machine. Not replicated —
	 *  each machine simulates independently. */
	bool bLocalCollapseApplied = false;
};
