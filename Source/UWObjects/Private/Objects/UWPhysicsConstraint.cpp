// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWPhysicsConstraint.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWPhysicsConstraint::AUWPhysicsConstraint()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	ConstraintComponent = CreateDefaultSubobject<UPhysicsConstraintComponent>(TEXT("ConstraintComponent"));
	ConstraintComponent->SetupAttachment(Root);
}

void AUWPhysicsConstraint::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		ConfigureConstraint();

		if (bAutoAttach)
		{
			AutoAttachToOverlapping();
		}
		else
		{
			AttachActors();
		}
	}
}

void AUWPhysicsConstraint::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWPhysicsConstraint, bIsBroken);
	DOREPLIFETIME(AUWPhysicsConstraint, bIsLocked);
}

void AUWPhysicsConstraint::OnRep_IsBroken()
{
	if (bIsBroken)
	{
		OnConstraintBroken.Broadcast(this);
	}
}

void AUWPhysicsConstraint::ConfigureConstraint()
{
	if (!ConstraintComponent)
	{
		return;
	}

	// Remove any existing broken callback to avoid duplicate bindings on reconfigure
	ConstraintComponent->OnConstraintBroken.RemoveDynamic(this, &AUWPhysicsConstraint::OnConstraintBrokenCallback);

	FConstraintInstance& CI = ConstraintComponent->ConstraintInstance;

	// Reset all to locked by default
	CI.SetLinearXMotion(ELinearConstraintMotion::LCM_Locked);
	CI.SetLinearYMotion(ELinearConstraintMotion::LCM_Locked);
	CI.SetLinearZMotion(ELinearConstraintMotion::LCM_Locked);
	CI.SetAngularSwing1Motion(EAngularConstraintMotion::ACM_Locked);
	CI.SetAngularSwing2Motion(EAngularConstraintMotion::ACM_Locked);
	CI.SetAngularTwistMotion(EAngularConstraintMotion::ACM_Locked);

	switch (ConstraintType)
	{
	case EUWConstraintType::Fixed:
		// Everything locked — no additional configuration needed
		break;

	case EUWConstraintType::Hinge:
		// Allow rotation around twist axis (X) within limits
		if (AngularLimit >= 180.0f)
		{
			CI.SetAngularTwistLimit(EAngularConstraintMotion::ACM_Free, AngularLimit);
		}
		else
		{
			CI.SetAngularTwistLimit(EAngularConstraintMotion::ACM_Limited, AngularLimit);
		}
		break;

	case EUWConstraintType::Prismatic:
		// Allow linear movement along X axis
		if (LinearLimit <= 0.0f)
		{
			CI.SetLinearXMotion(ELinearConstraintMotion::LCM_Free);
		}
		else
		{
			CI.SetLinearXMotion(ELinearConstraintMotion::LCM_Limited);
			CI.SetLinearLimitSize(LinearLimit);
		}
		break;

	case EUWConstraintType::BallSocket:
		// Allow all angular, lock linear
		if (AngularLimit >= 180.0f)
		{
			CI.SetAngularSwing1Limit(EAngularConstraintMotion::ACM_Free, AngularLimit);
			CI.SetAngularSwing2Limit(EAngularConstraintMotion::ACM_Free, AngularLimit);
			CI.SetAngularTwistLimit(EAngularConstraintMotion::ACM_Free, AngularLimit);
		}
		else
		{
			CI.SetAngularSwing1Limit(EAngularConstraintMotion::ACM_Limited, AngularLimit);
			CI.SetAngularSwing2Limit(EAngularConstraintMotion::ACM_Limited, AngularLimit);
			CI.SetAngularTwistLimit(EAngularConstraintMotion::ACM_Limited, AngularLimit);
		}
		break;

	case EUWConstraintType::Free:
		// All DOFs free — acts as spring/damper connection
		CI.SetLinearXMotion(ELinearConstraintMotion::LCM_Free);
		CI.SetLinearYMotion(ELinearConstraintMotion::LCM_Free);
		CI.SetLinearZMotion(ELinearConstraintMotion::LCM_Free);
		CI.SetAngularSwing1Motion(EAngularConstraintMotion::ACM_Free);
		CI.SetAngularSwing2Motion(EAngularConstraintMotion::ACM_Free);
		CI.SetAngularTwistMotion(EAngularConstraintMotion::ACM_Free);
		break;
	}

	// Configure spring if stiffness > 0
	if (Stiffness > 0.0f)
	{
		// Linear drive: PositionStrength=Stiffness, VelocityStrength=Damping, ForceLimit=0 (unlimited)
		CI.SetLinearDriveParams(Stiffness, Damping, 0.0f);
		// Angular drive: Spring=Stiffness, Damping=Damping, ForceLimit=0 (unlimited)
		CI.SetAngularDriveParams(Stiffness, Damping, 0.0f);

		// Enable position drive for spring behavior
		CI.SetLinearPositionDrive(true, true, true);
		CI.SetOrientationDriveSLERP(true);
		CI.SetLinearPositionTarget(FVector::ZeroVector);
		CI.SetAngularOrientationTarget(FQuat::Identity);
	}

	// Configure breakable
	if (BreakForce > 0.0f)
	{
		CI.SetLinearBreakable(true, BreakForce);
		CI.SetAngularBreakable(true, BreakForce);

		ConstraintComponent->OnConstraintBroken.AddDynamic(this, &AUWPhysicsConstraint::OnConstraintBrokenCallback);
	}
	else
	{
		CI.SetLinearBreakable(false, 0.0f);
		CI.SetAngularBreakable(false, 0.0f);
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsConstraint %s: Configured as %s (Break=%.0f, Stiffness=%.0f, Damping=%.0f)"),
		*GetName(),
		*UEnum::GetValueAsString(ConstraintType),
		BreakForce, Stiffness, Damping);
}

void AUWPhysicsConstraint::AttachActors()
{
	if (!ConstraintComponent)
	{
		return;
	}

	AActor* Actor1 = ConstrainedActor1.Get();
	AActor* Actor2 = ConstrainedActor2.Get();

	if (!Actor1 && !Actor2)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("PhysicsConstraint %s: No actors to constrain"), *GetName());
		return;
	}

	// Find primitive components on each actor
	UPrimitiveComponent* Comp1 = nullptr;
	UPrimitiveComponent* Comp2 = nullptr;

	if (Actor1)
	{
		Comp1 = Cast<UPrimitiveComponent>(Actor1->GetRootComponent());
		if (!Comp1)
		{
			// Try to find any primitive component
			Comp1 = Actor1->FindComponentByClass<UPrimitiveComponent>();
		}
	}

	if (Actor2)
	{
		Comp2 = Cast<UPrimitiveComponent>(Actor2->GetRootComponent());
		if (!Comp2)
		{
			Comp2 = Actor2->FindComponentByClass<UPrimitiveComponent>();
		}
	}

	// Constraint needs at least one component; the other defaults to world
	if (Comp1)
	{
		ConstraintComponent->SetConstrainedComponents(Comp1, NAME_None, Comp2, NAME_None);
	}
	else if (Comp2)
	{
		ConstraintComponent->SetConstrainedComponents(Comp2, NAME_None, nullptr, NAME_None);
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsConstraint %s: Attached Actor1=%s, Actor2=%s"),
		*GetName(),
		Actor1 ? *Actor1->GetName() : TEXT("World"),
		Actor2 ? *Actor2->GetName() : TEXT("World"));
}

void AUWPhysicsConstraint::AutoAttachToOverlapping()
{
	if (!ConstraintComponent)
	{
		return;
	}

	// Find nearby physics actors by overlap query
	TArray<FOverlapResult> Overlaps;
	FCollisionShape Sphere = FCollisionShape::MakeSphere(200.0f);
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	if (!GetWorld())
	{
		return;
	}

	GetWorld()->OverlapMultiByChannel(
		Overlaps,
		GetActorLocation(),
		FQuat::Identity,
		ECC_PhysicsBody,
		Sphere,
		QueryParams
	);

	UPrimitiveComponent* Comp1 = nullptr;
	UPrimitiveComponent* Comp2 = nullptr;

	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* OverlapComp = Overlap.GetComponent();
		if (!OverlapComp || !OverlapComp->IsSimulatingPhysics())
		{
			continue;
		}

		if (!Comp1)
		{
			Comp1 = OverlapComp;
		}
		else if (!Comp2 && OverlapComp != Comp1)
		{
			Comp2 = OverlapComp;
			break;
		}
	}

	if (Comp1)
	{
		ConstraintComponent->SetConstrainedComponents(Comp1, NAME_None, Comp2, NAME_None);

		// Store found actors for reference
		if (Comp1->GetOwner())
		{
			ConstrainedActor1 = Comp1->GetOwner();
		}
		if (Comp2 && Comp2->GetOwner())
		{
			ConstrainedActor2 = Comp2->GetOwner();
		}

		UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsConstraint %s: Auto-attached to %s and %s"),
			*GetName(),
			Comp1->GetOwner() ? *Comp1->GetOwner()->GetName() : TEXT("Unknown"),
			Comp2 ? (Comp2->GetOwner() ? *Comp2->GetOwner()->GetName() : TEXT("Unknown")) : TEXT("World"));
	}
	else
	{
		UE_LOG(LogUWObjects, Warning, TEXT("PhysicsConstraint %s: Auto-attach found no physics actors nearby"), *GetName());
	}
}

void AUWPhysicsConstraint::OnConstraintBrokenCallback(int32 ConstraintIndex)
{
	if (bIsBroken)
	{
		return; // Already broken
	}

	bIsBroken = true;

	OnConstraintBroken.Broadcast(this);
	K2_OnConstraintBroken();

	// Send signal to connected primitives
	FUWSignalPayload BrokenPayload;
	BrokenPayload.SignalName = FName(TEXT("OnConstraintBroken"));
	BrokenPayload.bBoolValue = true;
	BrokenPayload.RelatedActor = this;
	SendSignal(FName(TEXT("OnConstraintBroken")), BrokenPayload);

	UE_LOG(LogUWObjects, Log, TEXT("PhysicsConstraint %s: Broken by force"), *GetName());
}

void AUWPhysicsConstraint::BreakConstraint()
{
	if (bIsBroken)
	{
		return;
	}

	bIsBroken = true;

	if (ConstraintComponent)
	{
		ConstraintComponent->BreakConstraint();
	}

	OnConstraintBroken.Broadcast(this);
	K2_OnConstraintBroken();

	FUWSignalPayload BrokenPayload;
	BrokenPayload.SignalName = FName(TEXT("OnConstraintBroken"));
	BrokenPayload.bBoolValue = true;
	BrokenPayload.RelatedActor = this;
	SendSignal(FName(TEXT("OnConstraintBroken")), BrokenPayload);

	UE_LOG(LogUWObjects, Log, TEXT("PhysicsConstraint %s: Force-broken"), *GetName());
}

void AUWPhysicsConstraint::RebuildConstraint()
{
	if (!bIsBroken)
	{
		return;
	}

	bIsBroken = false;

	// Re-configure and re-attach
	ConfigureConstraint();
	AttachActors();

	K2_OnConstraintRebuilt();

	UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsConstraint %s: Rebuilt"), *GetName());
}

void AUWPhysicsConstraint::LockConstraint()
{
	if (!ConstraintComponent || bIsBroken)
	{
		return;
	}

	bIsLocked = true;

	FConstraintInstance& CI = ConstraintComponent->ConstraintInstance;

	// Lock all degrees of freedom
	CI.SetLinearXMotion(ELinearConstraintMotion::LCM_Locked);
	CI.SetLinearYMotion(ELinearConstraintMotion::LCM_Locked);
	CI.SetLinearZMotion(ELinearConstraintMotion::LCM_Locked);
	CI.SetAngularSwing1Motion(EAngularConstraintMotion::ACM_Locked);
	CI.SetAngularSwing2Motion(EAngularConstraintMotion::ACM_Locked);
	CI.SetAngularTwistMotion(EAngularConstraintMotion::ACM_Locked);

	ConstraintComponent->InitComponentConstraint();

	UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsConstraint %s: Locked"), *GetName());
}

void AUWPhysicsConstraint::UnlockConstraint()
{
	if (!ConstraintComponent || bIsBroken)
	{
		return;
	}

	bIsLocked = false;

	// Restore original configuration
	ConfigureConstraint();

	// Re-attach to keep constraint active
	AttachActors();

	UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsConstraint %s: Unlocked"), *GetName());
}

void AUWPhysicsConstraint::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Break")))
	{
		BreakConstraint();
	}
	else if (SignalName == FName(TEXT("Rebuild")))
	{
		RebuildConstraint();
	}
	else if (SignalName == FName(TEXT("Lock")))
	{
		LockConstraint();
	}
	else if (SignalName == FName(TEXT("Unlock")))
	{
		UnlockConstraint();
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
}

void AUWPhysicsConstraint::Reset()
{
	Super::Reset();

	bIsBroken = false;
	bIsLocked = false;

	ConfigureConstraint();
	AttachActors();

	UE_LOG(LogUWObjects, Verbose, TEXT("PhysicsConstraint %s: Reset"), *GetName());
}
