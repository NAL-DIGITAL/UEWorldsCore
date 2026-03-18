// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWLaserMirror.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ArrowComponent.h"
#include "UWObjects.h"

AUWLaserMirror::AUWLaserMirror()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	MirrorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MirrorMesh"));
	MirrorMesh->SetupAttachment(Root);
	MirrorMesh->SetMobility(EComponentMobility::Movable);
	MirrorMesh->SetCollisionProfileName(TEXT("BlockAll"));

	ReflectionPlane = CreateDefaultSubobject<UArrowComponent>(TEXT("ReflectionPlane"));
	ReflectionPlane->SetupAttachment(MirrorMesh);
	ReflectionPlane->SetRelativeRotation(FRotator::ZeroRotator);
	ReflectionPlane->SetArrowColor(FLinearColor::Green);
	ReflectionPlane->SetArrowSize(0.5f);
#if WITH_EDITORONLY_DATA
	ReflectionPlane->bIsScreenSizeScaled = false;
#endif
}

void AUWLaserMirror::BeginPlay()
{
	Super::BeginPlay();

	InitialRotation = GetActorRotation();
	CurrentAngle = 0.0f;
}

FVector AUWLaserMirror::GetMirrorNormal() const
{
	if (MirrorMesh)
	{
		return MirrorMesh->GetForwardVector();
	}
	return GetActorForwardVector();
}

FVector AUWLaserMirror::GetReflectionDirection(FVector InDirection) const
{
	const FVector Normal = GetMirrorNormal();
	const FVector NormalizedIn = InDirection.GetSafeNormal();

	if (NormalizedIn.IsNearlyZero())
	{
		return FVector::ZeroVector;
	}

	// Standard reflection formula: R = D - 2(D . N)N
	const FVector Reflected = NormalizedIn - 2.0f * FVector::DotProduct(NormalizedIn, Normal) * Normal;

	return Reflected.GetSafeNormal();
}

void AUWLaserMirror::Rotate(float Degrees)
{
	if (!bIsRotatable)
	{
		return;
	}

	CurrentAngle += Degrees;

	// Normalize to 0-360
	CurrentAngle = FMath::Fmod(CurrentAngle, 360.0f);
	if (CurrentAngle < 0.0f)
	{
		CurrentAngle += 360.0f;
	}

	ApplyRotation();

	OnMirrorRotated.Broadcast(this, CurrentAngle);
	K2_OnMirrorRotated(CurrentAngle);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("MirrorRotated"));
	Payload.Value = CurrentAngle;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("MirrorRotated")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("LaserMirror %s: Rotated to %.1f degrees"),
		*GetName(), CurrentAngle);
}

void AUWLaserMirror::SetMirrorRotation(float Degrees)
{
	if (!bIsRotatable)
	{
		return;
	}

	CurrentAngle = FMath::Fmod(Degrees, 360.0f);
	if (CurrentAngle < 0.0f)
	{
		CurrentAngle += 360.0f;
	}

	ApplyRotation();

	OnMirrorRotated.Broadcast(this, CurrentAngle);
	K2_OnMirrorRotated(CurrentAngle);

	UE_LOG(LogUWObjects, Verbose, TEXT("LaserMirror %s: Set rotation to %.1f degrees"),
		*GetName(), CurrentAngle);
}

void AUWLaserMirror::RotateStep()
{
	Rotate(RotationStep);
}

void AUWLaserMirror::RotateStepReverse()
{
	Rotate(-RotationStep);
}

void AUWLaserMirror::SetLaserHit(bool bHit)
{
	const bool bWasHit = bIsActivatedByLaser;
	bIsActivatedByLaser = bHit;

	if (bHit && !bWasHit)
	{
		OnLaserHit.Broadcast(this);
		K2_OnLaserHit();

		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("LaserHit"));
		Payload.bBoolValue = true;
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("LaserHit")), Payload);
	}
}

void AUWLaserMirror::ApplyRotation()
{
	FRotator NewRotation = InitialRotation;

	switch (RotationAxis)
	{
	case EAxis::X:
		NewRotation.Roll += CurrentAngle;
		break;
	case EAxis::Y:
		NewRotation.Pitch += CurrentAngle;
		break;
	case EAxis::Z:
	default:
		NewRotation.Yaw += CurrentAngle;
		break;
	}

	SetActorRotation(NewRotation);
}

void AUWLaserMirror::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Rotate")))
	{
		Rotate(Payload.Value);
	}
	else if (SignalName == FName(TEXT("RotateStep")))
	{
		RotateStep();
	}
	else if (SignalName == FName(TEXT("RotateStepReverse")))
	{
		RotateStepReverse();
	}
	else if (SignalName == FName(TEXT("SetRotation")))
	{
		SetMirrorRotation(Payload.Value);
	}
}

void AUWLaserMirror::Reset()
{
	Super::Reset();

	CurrentAngle = 0.0f;
	bIsActivatedByLaser = false;
	SetActorRotation(InitialRotation);
}
