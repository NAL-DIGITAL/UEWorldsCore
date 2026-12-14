// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWCollapsibleStructure.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWCollapsibleStructure::AUWCollapsibleStructure()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	// The geometry collection IS the building, so it is the root. RestCollection is assigned
	// per-instance in the editor (anchored clusters keep it standing until TriggerCollapse).
	Structure = CreateDefaultSubobject<UGeometryCollectionComponent>(TEXT("Structure"));
	RootComponent = Structure;
}

void AUWCollapsibleStructure::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWCollapsibleStructure, bCollapsed);
}

void AUWCollapsibleStructure::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	// A connected support (e.g. an AUWDestructibleObject pillar) was destroyed/breached.
	// Chaos has no load-bearing knowledge, so this signal IS our structural-integrity model:
	// losing the support triggers the collapse, radiating from where the support failed.
	if (SignalName == FName(TEXT("Destroyed")) || SignalName == FName(TEXT("Breached")))
	{
		// Prefer the support's reported failure point; fall back to its actor location, then ours.
		FVector Origin = Payload.Location;
		if (Origin.IsNearlyZero() && IsValid(Payload.RelatedActor))
		{
			Origin = Payload.RelatedActor->GetActorLocation();
		}
		else if (Origin.IsNearlyZero() && IsValid(Sender))
		{
			Origin = Sender->GetActorLocation();
		}

		TriggerCollapse(Origin, CollapseRadius, CollapseStrain);
	}
}

void AUWCollapsibleStructure::TriggerCollapse(const FVector& OriginWorld, float Radius, float Strain)
{
	// One-shot.
	if (bCollapsed)
	{
		return;
	}

	// Server-authoritative: the server owns the decision and replicates the cause. Signals are
	// already routed server-side, so on a client this is simply a no-op.
	if (!HasAuthority())
	{
		return;
	}

	bCollapsed = true;

	// Re-simulate the strain on every client + the server. NetMulticast runs locally on the
	// server too, so this also drives the server-side collapse (and standalone / listen server).
	Multicast_Collapse(OriginWorld, Radius, Strain);

	// Notify connected primitives that the structure has come down.
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Collapsed"));
	Payload.Location = OriginWorld;
	Payload.bBoolValue = true;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("Collapsed")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("CollapsibleStructure %s: Collapse triggered at %s (radius %.0f, strain %.0f)"),
		*GetName(), *OriginWorld.ToString(), Radius, Strain);
}

void AUWCollapsibleStructure::Multicast_Collapse_Implementation(FVector Origin, float Radius, float Strain)
{
	ApplyCollapsePhysics(Origin, Radius, Strain);
	K2_OnCollapsed(Origin);
}

void AUWCollapsibleStructure::OnRep_bCollapsed()
{
	// Late-joiner fallback: a client that joined after the multicast fired still needs the
	// structure to look collapsed (not standing). Re-simulate from the actor location — debris
	// will not match other clients, which is acceptable (cosmetic, as documented).
	if (bCollapsed && !bLocalCollapseApplied)
	{
		ApplyCollapsePhysics(GetActorLocation(), CollapseRadius, CollapseStrain);
		K2_OnCollapsed(GetActorLocation());
	}
}

void AUWCollapsibleStructure::ApplyCollapsePhysics(const FVector& Origin, float Radius, float Strain)
{
	// Idempotent: the multicast and the OnRep fallback can both fire on a given machine; only
	// the first one applies the strain.
	if (bLocalCollapseApplied)
	{
		return;
	}
	bLocalCollapseApplied = true;

	if (!Structure)
	{
		return;
	}

	// 1) Release the anchors so the (previously kinematic/anchored) building is free to fall.
	Structure->RemoveAllAnchors();

	// 2) Apply radial strain so clusters whose center of mass lies within Radius of Origin break
	//    free and collapse under gravity. INDEX_NONE = no specific cluster targeted; the radial
	//    Location+Radius selects the affected pieces (the broad whole-structure MVP form).
	//    PropagationDepth/Factor (1 / 0.5) let the strain bleed one connection level outward with
	//    falloff so the collapse spreads from the failure point rather than snapping rigidly.
	//    NOTE (refinement): radius-scoped, support-local strain could be made more precise by
	//    mapping the destroyed support to specific cluster item indices via a HitResult; for the
	//    MVP we apply it broadly around Origin.
	Structure->ApplyExternalStrain(INDEX_NONE, Origin, Radius, /*PropagationDepth=*/1, /*PropagationFactor=*/0.5f, Strain);
}
