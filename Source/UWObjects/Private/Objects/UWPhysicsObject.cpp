// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWPhysicsObject.h"
#include "Components/StaticMeshComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWPhysicsObject::AUWPhysicsObject()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	PhysicsMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PhysicsMesh"));
	RootComponent = PhysicsMesh;
	PhysicsMesh->SetSimulatePhysics(true);
	PhysicsMesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	PhysicsMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	PhysicsMesh->SetEnableGravity(true);
	PhysicsMesh->SetNotifyRigidBodyCollision(true);
	PhysicsMesh->OnComponentHit.AddDynamic(this, &AUWPhysicsObject::OnMeshHit);
}

void AUWPhysicsObject::BeginPlay()
{
	Super::BeginPlay();

	OriginalLocation = GetActorLocation();
	OriginalRotation = GetActorRotation();

	ApplyPhysicalProperties();

	if (!bStartSimulating)
	{
		PhysicsMesh->SetSimulatePhysics(false);
	}
}

void AUWPhysicsObject::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bIsGrabbed)
	{
		UpdateGrabFollow(DeltaTime);
	}
}

void AUWPhysicsObject::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWPhysicsObject, bIsGrabbed);
	DOREPLIFETIME(AUWPhysicsObject, GrabberActor);
}

void AUWPhysicsObject::OnRep_IsGrabbed()
{
	if (bIsGrabbed)
	{
		OnGrabbed.Broadcast(this, GrabberActor.Get());
	}
	else
	{
		OnGrabReleased.Broadcast(this);
	}
}

void AUWPhysicsObject::ApplyPhysicalProperties()
{
	if (!PhysicsMesh)
	{
		return;
	}

	PhysicsMesh->BodyInstance.SetMassOverride(Mass);

	// Create and apply a runtime physical material with configured friction and restitution
	UPhysicalMaterial* PhysMat = NewObject<UPhysicalMaterial>(this);
	PhysMat->Friction = Friction;
	PhysMat->Restitution = Bounciness;
	PhysMat->bOverrideFrictionCombineMode = true;
	PhysMat->FrictionCombineMode = EFrictionCombineMode::Average;
	PhysMat->bOverrideRestitutionCombineMode = true;
	PhysMat->RestitutionCombineMode = EFrictionCombineMode::Max;
	PhysicsMesh->SetPhysMaterialOverride(PhysMat);
}

bool AUWPhysicsObject::IsSimulating() const
{
	return PhysicsMesh && PhysicsMesh->IsSimulatingPhysics();
}

bool AUWPhysicsObject::TryGrab(AActor* Grabber)
{
	if (!Grabber)
	{
		return false;
	}

	if (!bGrabbable)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsObject %s: Not grabbable"), *GetName());
		return false;
	}

	if (bIsGrabbed)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsObject %s: Already grabbed"), *GetName());
		return false;
	}

	if (IsDisabled())
	{
		return false;
	}

	// Check distance
	const float DistToGrabber = FVector::Distance(GetActorLocation(), Grabber->GetActorLocation());
	if (DistToGrabber > GrabDistance)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsObject %s: Grabber too far (%.0f > %.0f)"),
			*GetName(), DistToGrabber, GrabDistance);
		return false;
	}

	// Store pre-grab simulation state
	bWasSimulatingBeforeGrab = IsSimulating();

	// Disable physics while grabbed
	if (PhysicsMesh)
	{
		PhysicsMesh->SetSimulatePhysics(false);
		PhysicsMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	bIsGrabbed = true;
	GrabberActor = Grabber;

	OnGrabbed.Broadcast(this, Grabber);
	K2_OnGrabbed(Grabber);

	// Send signal to connected primitives
	FUWSignalPayload GrabPayload;
	GrabPayload.SignalName = FName(TEXT("OnGrabbed"));
	GrabPayload.bBoolValue = true;
	GrabPayload.RelatedActor = Grabber;
	SendSignal(FName(TEXT("OnGrabbed")), GrabPayload);

	UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsObject %s: Grabbed by %s"),
		*GetName(), *Grabber->GetName());

	return true;
}

void AUWPhysicsObject::ReleaseGrab()
{
	if (!bIsGrabbed)
	{
		return;
	}

	AActor* PreviousGrabber = GrabberActor.Get();

	bIsGrabbed = false;
	GrabberActor.Reset();

	// Re-enable physics
	if (PhysicsMesh)
	{
		PhysicsMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		if (bWasSimulatingBeforeGrab)
		{
			PhysicsMesh->SetSimulatePhysics(true);
		}
	}

	OnGrabReleased.Broadcast(this);
	K2_OnReleased();

	// Send signal to connected primitives
	FUWSignalPayload ReleasePayload;
	ReleasePayload.SignalName = FName(TEXT("OnReleased"));
	ReleasePayload.bBoolValue = false;
	ReleasePayload.RelatedActor = PreviousGrabber;
	SendSignal(FName(TEXT("OnReleased")), ReleasePayload);

	UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsObject %s: Released"), *GetName());
}

void AUWPhysicsObject::EnablePhysics()
{
	if (!PhysicsMesh)
	{
		return;
	}

	// Release grab first if held
	if (bIsGrabbed)
	{
		ReleaseGrab();
	}

	PhysicsMesh->SetSimulatePhysics(true);
	PhysicsMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsObject %s: Physics enabled"), *GetName());
}

void AUWPhysicsObject::DisablePhysics()
{
	if (!PhysicsMesh)
	{
		return;
	}

	// Release grab first if held
	if (bIsGrabbed)
	{
		ReleaseGrab();
	}

	PhysicsMesh->SetSimulatePhysics(false);

	UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsObject %s: Physics disabled"), *GetName());
}

void AUWPhysicsObject::ApplyForce(FVector Direction, float ForceMagnitude)
{
	if (!PhysicsMesh || !IsSimulating())
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsObject %s: Cannot apply force (not simulating)"), *GetName());
		return;
	}

	if (Direction.IsNearlyZero())
	{
		return;
	}

	Direction.Normalize();
	PhysicsMesh->AddImpulse(Direction * ForceMagnitude, NAME_None, true);

	UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsObject %s: Applied force %.1f in direction %s"),
		*GetName(), ForceMagnitude, *Direction.ToString());
}

void AUWPhysicsObject::UpdateGrabFollow(float DeltaTime)
{
	if (!GrabberActor.IsValid())
	{
		// Grabber is gone, release
		ReleaseGrab();
		return;
	}

	AActor* Grabber = GrabberActor.Get();
	const FVector GrabberLocation = Grabber->GetActorLocation();
	const FVector GrabberForward = Grabber->GetActorForwardVector();

	// Position object in front of the grabber
	const FVector TargetLocation = GrabberLocation + GrabberForward * GrabHoldDistance + FVector(0.0f, 0.0f, 50.0f);

	// Smooth interpolation for natural feel
	const FVector CurrentLocation = GetActorLocation();
	const FVector NewLocation = FMath::VInterpTo(CurrentLocation, TargetLocation, DeltaTime, 15.0f);
	SetActorLocation(NewLocation);
}

void AUWPhysicsObject::OnMeshHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	FVector NormalImpulse, const FHitResult& Hit)
{
	if (!OtherActor || !HasAuthority())
	{
		return;
	}

	const float ForceMag = NormalImpulse.Size();

	// Only trigger signal if impact is above threshold
	if (ForceMag < ImpactThreshold)
	{
		return;
	}

	OnPhysicsImpact.Broadcast(this, OtherActor, ForceMag);
	K2_OnPhysicsImpact(OtherActor, ForceMag);

	// Send impact signal to connected primitives
	FUWSignalPayload ImpactPayload;
	ImpactPayload.SignalName = FName(TEXT("OnPhysicsImpact"));
	ImpactPayload.Value = ForceMag;
	ImpactPayload.Location = Hit.ImpactPoint;
	ImpactPayload.RelatedActor = OtherActor;
	SendSignal(FName(TEXT("OnPhysicsImpact")), ImpactPayload);

	UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsObject %s: Impact with %s (force: %.0f)"),
		*GetName(), *OtherActor->GetName(), ForceMag);
}

bool AUWPhysicsObject::CanInteract_Implementation(AActor* InInstigator) const
{
	if (!bGrabbable || IsDisabled())
	{
		return false;
	}

	if (bIsGrabbed)
	{
		// If already grabbed by this actor, allow interaction (to release)
		return GrabberActor.Get() == InInstigator;
	}

	// Check distance
	if (InInstigator)
	{
		const float Dist = FVector::Distance(GetActorLocation(), InInstigator->GetActorLocation());
		return Dist <= GrabDistance;
	}

	return true;
}

bool AUWPhysicsObject::Interact_Implementation(AActor* InInstigator)
{
	if (bIsGrabbed && GrabberActor.Get() == InInstigator)
	{
		ReleaseGrab();
		return true;
	}

	return TryGrab(InInstigator);
}

FText AUWPhysicsObject::GetInteractionText_Implementation() const
{
	if (bIsGrabbed)
	{
		return FText::FromString(TEXT("Release"));
	}
	return FText::FromString(TEXT("Grab"));
}

void AUWPhysicsObject::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("ApplyForce")))
	{
		// Use Payload.Location as direction, Payload.Value as force magnitude
		FVector Direction = Payload.Location;
		float ForceMag = Payload.Value;
		if (ForceMag <= 0.0f)
		{
			ForceMag = 1000.0f; // Default force if not specified
		}
		ApplyForce(Direction, ForceMag);
	}
	else if (SignalName == FName(TEXT("EnablePhysics")))
	{
		EnablePhysics();
	}
	else if (SignalName == FName(TEXT("DisablePhysics")))
	{
		DisablePhysics();
	}
	else if (SignalName == FName(TEXT("Grab")))
	{
		if (Payload.RelatedActor)
		{
			TryGrab(Payload.RelatedActor);
		}
	}
	else if (SignalName == FName(TEXT("Release")))
	{
		ReleaseGrab();
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
}

void AUWPhysicsObject::Reset()
{
	Super::Reset();

	// Release if grabbed
	if (bIsGrabbed)
	{
		bIsGrabbed = false;
		GrabberActor.Reset();
	}

	// Restore original transform
	SetActorLocation(OriginalLocation);
	SetActorRotation(OriginalRotation);

	// Reset physics state
	if (PhysicsMesh)
	{
		PhysicsMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
		PhysicsMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		PhysicsMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

		if (bStartSimulating)
		{
			PhysicsMesh->SetSimulatePhysics(true);
		}
		else
		{
			PhysicsMesh->SetSimulatePhysics(false);
		}
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsObject %s: Reset to original state"), *GetName());
}
