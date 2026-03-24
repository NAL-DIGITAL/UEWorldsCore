// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWRope.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SplineComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWRope::AUWRope()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	RopeSpline = CreateDefaultSubobject<USplineComponent>(TEXT("RopeSpline"));
	RopeSpline->SetupAttachment(Root);
	RopeSpline->SetDrawDebug(true);

	CurrentLength = RopeLength;
}

void AUWRope::BeginPlay()
{
	Super::BeginPlay();

	OriginalLength = RopeLength;
	CurrentLength = RopeLength;

	if (HasAuthority())
	{
		BuildRopeChain();
	}

	UpdateRopeVisual();
}

void AUWRope::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bIsBroken)
	{
		UpdateRopeVisual();
	}
}

void AUWRope::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DestroyRopeChain();
	Super::EndPlay(EndPlayReason);
}

void AUWRope::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWRope, bIsBroken);
	DOREPLIFETIME(AUWRope, CurrentLength);
}

void AUWRope::OnRep_IsBroken()
{
	if (bIsBroken)
	{
		OnRopeBroken.Broadcast(this);
	}
}

FVector AUWRope::GetStartPosition() const
{
	AActor* Start = StartActor.Get();
	if (Start)
	{
		return Start->GetActorLocation();
	}

	// If StartPoint is zero and we have no actor, use our own location
	if (StartPoint.IsNearlyZero())
	{
		return GetActorLocation();
	}

	return StartPoint;
}

FVector AUWRope::GetEndPosition() const
{
	AActor* End = EndActor.Get();
	if (End)
	{
		return End->GetActorLocation();
	}

	// If EndPoint is relative (default), offset from actor location
	if (EndPoint.Equals(FVector(500.0f, 0.0f, 0.0f)))
	{
		return GetActorLocation() + FVector(RopeLength, 0.0f, 0.0f);
	}

	return EndPoint;
}

void AUWRope::BuildRopeChain()
{
	// Clean up any existing chain
	DestroyRopeChain();

	if (NumSegments < 2)
	{
		NumSegments = 2;
	}

	const FVector Start = GetStartPosition();
	const FVector End = GetEndPosition();
	const FVector RopeDir = (End - Start).GetSafeNormal();
	const float SegmentLength = CurrentLength / static_cast<float>(NumSegments);
	const float SegmentRadius = FMath::Max(RopeWidth * 0.5f, 1.0f);

	// Create segment bodies
	for (int32 i = 0; i < NumSegments; ++i)
	{
		const float Alpha = (static_cast<float>(i) + 0.5f) / static_cast<float>(NumSegments);
		const FVector SegmentPos = FMath::Lerp(Start, End, Alpha);

		FName BodyName = *FString::Printf(TEXT("RopeSegment_%d"), i);
		USphereComponent* SegBody = NewObject<USphereComponent>(this, BodyName);
		SegBody->RegisterComponent();
		SegBody->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
		SegBody->SetWorldLocation(SegmentPos);
		SegBody->SetSphereRadius(SegmentRadius);
		SegBody->SetCollisionProfileName(TEXT("PhysicsActor"));
		SegBody->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		SegBody->SetSimulatePhysics(true);
		SegBody->SetEnableGravity(true);
		SegBody->SetVisibility(false); // Visual handled by spline
		SegBody->BodyInstance.SetMassOverride(1.0f); // Light segments

		SegmentBodies.Add(SegBody);
	}

	// Create constraints between consecutive segments
	for (int32 i = 0; i < NumSegments - 1; ++i)
	{
		UPhysicsConstraintComponent* Constraint = CreateSegmentConstraint(
			SegmentBodies[i], SegmentBodies[i + 1], SegmentLength);
		if (Constraint)
		{
			SegmentConstraints.Add(Constraint);
		}
	}

	// Create constraint from start anchor to first segment
	AActor* StartActorResolved = StartActor.Get();
	if (StartActorResolved)
	{
		UPrimitiveComponent* StartComp = Cast<UPrimitiveComponent>(StartActorResolved->GetRootComponent());
		if (!StartComp)
		{
			StartComp = StartActorResolved->FindComponentByClass<UPrimitiveComponent>();
		}

		if (StartComp && SegmentBodies.Num() > 0)
		{
			StartConstraint = NewObject<UPhysicsConstraintComponent>(this, TEXT("StartConstraint"));
			StartConstraint->RegisterComponent();
			StartConstraint->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
			StartConstraint->SetWorldLocation(GetStartPosition());
			StartConstraint->SetConstrainedComponents(StartComp, NAME_None, SegmentBodies[0], NAME_None);

			FConstraintInstance& CI = StartConstraint->ConstraintInstance;
			CI.SetLinearXMotion(ELinearConstraintMotion::LCM_Limited);
			CI.SetLinearYMotion(ELinearConstraintMotion::LCM_Limited);
			CI.SetLinearZMotion(ELinearConstraintMotion::LCM_Limited);
			CI.SetLinearLimitSize(SegmentLength * 0.5f);
			CI.SetAngularSwing1Motion(EAngularConstraintMotion::ACM_Free);
			CI.SetAngularSwing2Motion(EAngularConstraintMotion::ACM_Free);
			CI.SetAngularTwistMotion(EAngularConstraintMotion::ACM_Free);
		}
	}
	else if (SegmentBodies.Num() > 0)
	{
		// No start actor — pin first segment to world at start position
		StartConstraint = NewObject<UPhysicsConstraintComponent>(this, TEXT("StartConstraint"));
		StartConstraint->RegisterComponent();
		StartConstraint->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
		StartConstraint->SetWorldLocation(GetStartPosition());
		StartConstraint->SetConstrainedComponents(SegmentBodies[0], NAME_None, nullptr, NAME_None);

		FConstraintInstance& CI = StartConstraint->ConstraintInstance;
		CI.SetLinearXMotion(ELinearConstraintMotion::LCM_Limited);
		CI.SetLinearYMotion(ELinearConstraintMotion::LCM_Limited);
		CI.SetLinearZMotion(ELinearConstraintMotion::LCM_Limited);
		CI.SetLinearLimitSize(SegmentLength * 0.5f);
		CI.SetAngularSwing1Motion(EAngularConstraintMotion::ACM_Free);
		CI.SetAngularSwing2Motion(EAngularConstraintMotion::ACM_Free);
		CI.SetAngularTwistMotion(EAngularConstraintMotion::ACM_Free);
	}

	// Create constraint from last segment to end anchor
	AActor* EndActorResolved = EndActor.Get();
	if (EndActorResolved)
	{
		UPrimitiveComponent* EndComp = Cast<UPrimitiveComponent>(EndActorResolved->GetRootComponent());
		if (!EndComp)
		{
			EndComp = EndActorResolved->FindComponentByClass<UPrimitiveComponent>();
		}

		if (EndComp && SegmentBodies.Num() > 0)
		{
			EndConstraint = NewObject<UPhysicsConstraintComponent>(this, TEXT("EndConstraint"));
			EndConstraint->RegisterComponent();
			EndConstraint->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
			EndConstraint->SetWorldLocation(GetEndPosition());
			EndConstraint->SetConstrainedComponents(SegmentBodies.Last(), NAME_None, EndComp, NAME_None);

			FConstraintInstance& CI = EndConstraint->ConstraintInstance;
			CI.SetLinearXMotion(ELinearConstraintMotion::LCM_Limited);
			CI.SetLinearYMotion(ELinearConstraintMotion::LCM_Limited);
			CI.SetLinearZMotion(ELinearConstraintMotion::LCM_Limited);
			CI.SetLinearLimitSize(SegmentLength * 0.5f);
			CI.SetAngularSwing1Motion(EAngularConstraintMotion::ACM_Free);
			CI.SetAngularSwing2Motion(EAngularConstraintMotion::ACM_Free);
			CI.SetAngularTwistMotion(EAngularConstraintMotion::ACM_Free);
		}
	}
	else if (SegmentBodies.Num() > 0)
	{
		// No end actor — pin last segment to world at end position
		EndConstraint = NewObject<UPhysicsConstraintComponent>(this, TEXT("EndConstraint"));
		EndConstraint->RegisterComponent();
		EndConstraint->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
		EndConstraint->SetWorldLocation(GetEndPosition());
		EndConstraint->SetConstrainedComponents(SegmentBodies.Last(), NAME_None, nullptr, NAME_None);

		FConstraintInstance& CI = EndConstraint->ConstraintInstance;
		CI.SetLinearXMotion(ELinearConstraintMotion::LCM_Limited);
		CI.SetLinearYMotion(ELinearConstraintMotion::LCM_Limited);
		CI.SetLinearZMotion(ELinearConstraintMotion::LCM_Limited);
		CI.SetLinearLimitSize(SegmentLength * 0.5f);
		CI.SetAngularSwing1Motion(EAngularConstraintMotion::ACM_Free);
		CI.SetAngularSwing2Motion(EAngularConstraintMotion::ACM_Free);
		CI.SetAngularTwistMotion(EAngularConstraintMotion::ACM_Free);
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("Rope %s: Built chain with %d segments (length=%.0f)"),
		*GetName(), NumSegments, CurrentLength);
}

void AUWRope::DestroyRopeChain()
{
	for (UPhysicsConstraintComponent* Constraint : SegmentConstraints)
	{
		if (Constraint)
		{
			Constraint->DestroyComponent();
		}
	}
	SegmentConstraints.Empty();

	for (USphereComponent* Body : SegmentBodies)
	{
		if (Body)
		{
			Body->DestroyComponent();
		}
	}
	SegmentBodies.Empty();

	if (StartConstraint)
	{
		StartConstraint->DestroyComponent();
		StartConstraint = nullptr;
	}

	if (EndConstraint)
	{
		EndConstraint->DestroyComponent();
		EndConstraint = nullptr;
	}
}

UPhysicsConstraintComponent* AUWRope::CreateSegmentConstraint(UPrimitiveComponent* Comp1, UPrimitiveComponent* Comp2, float SegmentLength)
{
	if (!Comp1 || !Comp2)
	{
		return nullptr;
	}

	FName ConstraintName = *FString::Printf(TEXT("RopeConstraint_%d"), SegmentConstraints.Num());
	UPhysicsConstraintComponent* Constraint = NewObject<UPhysicsConstraintComponent>(this, ConstraintName);
	Constraint->RegisterComponent();
	Constraint->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);

	// Position at midpoint between the two bodies
	const FVector MidPoint = (Comp1->GetComponentLocation() + Comp2->GetComponentLocation()) * 0.5f;
	Constraint->SetWorldLocation(MidPoint);

	Constraint->SetConstrainedComponents(Comp1, NAME_None, Comp2, NAME_None);

	FConstraintInstance& CI = Constraint->ConstraintInstance;

	// Allow limited linear movement (rope segment stretch)
	CI.SetLinearXMotion(ELinearConstraintMotion::LCM_Limited);
	CI.SetLinearYMotion(ELinearConstraintMotion::LCM_Limited);
	CI.SetLinearZMotion(ELinearConstraintMotion::LCM_Limited);
	CI.SetLinearLimitSize(SegmentLength);

	// Allow free rotation (rope is flexible)
	CI.SetAngularSwing1Motion(EAngularConstraintMotion::ACM_Free);
	CI.SetAngularSwing2Motion(EAngularConstraintMotion::ACM_Free);
	CI.SetAngularTwistMotion(EAngularConstraintMotion::ACM_Free);

	// Configure breakable if enabled
	if (bBreakable && BreakForce > 0.0f)
	{
		CI.SetLinearBreakable(true, BreakForce);
		CI.SetAngularBreakable(true, BreakForce);
		Constraint->OnConstraintBroken.AddDynamic(this, &AUWRope::OnSegmentConstraintBroken);
	}

	return Constraint;
}

void AUWRope::OnSegmentConstraintBroken(int32 ConstraintIndex)
{
	if (bIsBroken)
	{
		return; // Already broken
	}

	bIsBroken = true;

	OnRopeBroken.Broadcast(this);
	K2_OnRopeBroken();

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("OnRopeBroken"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("OnRopeBroken")), Payload);

	UE_LOG(LogUWObjects, Log, TEXT("Rope %s: Broken at segment %d"), *GetName(), ConstraintIndex);
}

void AUWRope::UpdateRopeVisual()
{
	if (!RopeSpline || SegmentBodies.Num() == 0)
	{
		return;
	}

	// Build spline points from segment positions
	TArray<FVector> SplinePoints;

	// Add start position
	SplinePoints.Add(GetStartPosition());

	// Add each segment body position
	for (const USphereComponent* Body : SegmentBodies)
	{
		if (Body)
		{
			SplinePoints.Add(Body->GetComponentLocation());
		}
	}

	// Add end position
	SplinePoints.Add(GetEndPosition());

	// Update spline
	if (SplinePoints.Num() >= 2)
	{
		RopeSpline->ClearSplinePoints(false);
		for (int32 i = 0; i < SplinePoints.Num(); ++i)
		{
			// Convert world positions to local space for the spline
			const FVector LocalPos = RopeSpline->GetComponentTransform().InverseTransformPosition(SplinePoints[i]);
			RopeSpline->AddSplinePoint(LocalPos, ESplineCoordinateSpace::Local, false);
		}
		RopeSpline->UpdateSpline();
	}
}

void AUWRope::CutRope()
{
	if (bIsBroken)
	{
		return;
	}

	bIsBroken = true;

	// Break all constraints to free segments
	for (UPhysicsConstraintComponent* Constraint : SegmentConstraints)
	{
		if (Constraint)
		{
			Constraint->BreakConstraint();
		}
	}

	if (StartConstraint)
	{
		StartConstraint->BreakConstraint();
	}

	if (EndConstraint)
	{
		EndConstraint->BreakConstraint();
	}

	OnRopeBroken.Broadcast(this);
	K2_OnRopeBroken();

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("OnRopeBroken"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("OnRopeBroken")), Payload);

	UE_LOG(LogUWObjects, Log, TEXT("Rope %s: Cut"), *GetName());
}

void AUWRope::RepairRope()
{
	if (!bIsBroken)
	{
		return;
	}

	bIsBroken = false;
	CurrentLength = OriginalLength;

	// Rebuild the entire chain
	BuildRopeChain();

	K2_OnRopeRepaired();

	UE_LOG(LogUWObjects, Verbose, TEXT("Rope %s: Repaired"), *GetName());
}

void AUWRope::ExtendRope(float Amount)
{
	if (bIsBroken || Amount <= 0.0f)
	{
		return;
	}

	CurrentLength += Amount;

	// Rebuild with new length
	BuildRopeChain();

	UE_LOG(LogUWObjects, Verbose, TEXT("Rope %s: Extended by %.0f to %.0f"), *GetName(), Amount, CurrentLength);
}

void AUWRope::RetractRope(float Amount)
{
	if (bIsBroken || Amount <= 0.0f)
	{
		return;
	}

	// Don't retract below a minimum
	const float MinLength = 10.0f;
	CurrentLength = FMath::Max(CurrentLength - Amount, MinLength);

	// Rebuild with new length
	BuildRopeChain();

	UE_LOG(LogUWObjects, Verbose, TEXT("Rope %s: Retracted by %.0f to %.0f"), *GetName(), Amount, CurrentLength);
}

void AUWRope::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Cut")))
	{
		CutRope();
	}
	else if (SignalName == FName(TEXT("Repair")))
	{
		RepairRope();
	}
	else if (SignalName == FName(TEXT("Extend")))
	{
		float Amount = Payload.Value;
		if (Amount <= 0.0f)
		{
			Amount = 50.0f; // Default extension amount
		}
		ExtendRope(Amount);
	}
	else if (SignalName == FName(TEXT("Retract")))
	{
		float Amount = Payload.Value;
		if (Amount <= 0.0f)
		{
			Amount = 50.0f; // Default retraction amount
		}
		RetractRope(Amount);
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
}

void AUWRope::Reset()
{
	Super::Reset();

	bIsBroken = false;
	CurrentLength = OriginalLength;

	BuildRopeChain();

	UE_LOG(LogUWObjects, Verbose, TEXT("Rope %s: Reset"), *GetName());
}
