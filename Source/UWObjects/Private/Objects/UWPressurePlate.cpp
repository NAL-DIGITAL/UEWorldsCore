// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWPressurePlate.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UEWorldsGameplay.h"

AUWPressurePlate::AUWPressurePlate()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	PlateMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlateMesh"));
	PlateMesh->SetupAttachment(Root);
	PlateMesh->SetCollisionProfileName(TEXT("BlockAll"));

	DetectionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("DetectionBox"));
	DetectionBox->SetupAttachment(Root);
	DetectionBox->SetBoxExtent(FVector(75.0f, 75.0f, 20.0f));
	DetectionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	DetectionBox->SetGenerateOverlapEvents(true);
}

void AUWPressurePlate::BeginPlay()
{
	Super::BeginPlay();

	if (PlateMesh)
	{
		InitialMeshLocation = PlateMesh->GetRelativeLocation();
	}

	if (DetectionBox)
	{
		DetectionBox->OnComponentBeginOverlap.AddDynamic(this, &AUWPressurePlate::OnOverlapBegin);
		DetectionBox->OnComponentEndOverlap.AddDynamic(this, &AUWPressurePlate::OnOverlapEnd);
	}
}

void AUWPressurePlate::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateVisual(DeltaTime);
}

void AUWPressurePlate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWPressurePlate, bIsPressed);
}

void AUWPressurePlate::OnRep_IsPressed()
{
	if (bIsPressed)
	{
		OnPressed.Broadcast(this);
	}
	else
	{
		OnPlateReleased.Broadcast(this);
	}
}

void AUWPressurePlate::OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this)
	{
		return;
	}

	if (!PassesActorFilter(OtherActor))
	{
		return;
	}

	// Avoid duplicates
	for (const TWeakObjectPtr<AActor>& Existing : OverlappingActors)
	{
		if (Existing.Get() == OtherActor)
		{
			return;
		}
	}

	OverlappingActors.Add(OtherActor);
	RecalculateWeight();
	EvaluatePressedState();
}

void AUWPressurePlate::OnOverlapEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!OtherActor)
	{
		return;
	}

	OverlappingActors.RemoveAll([OtherActor](const TWeakObjectPtr<AActor>& Weak)
	{
		return !Weak.IsValid() || Weak.Get() == OtherActor;
	});

	RecalculateWeight();
	EvaluatePressedState();
}

void AUWPressurePlate::RecalculateWeight()
{
	// Clean up stale references
	OverlappingActors.RemoveAll([](const TWeakObjectPtr<AActor>& Weak)
	{
		return !Weak.IsValid();
	});

	float Weight = 0.0f;
	for (const TWeakObjectPtr<AActor>& Weak : OverlappingActors)
	{
		if (Weak.IsValid())
		{
			Weight += 1.0f;
		}
	}
	CurrentWeight = Weight;
}

void AUWPressurePlate::EvaluatePressedState()
{
	if (IsDisabled() || !IsActive())
	{
		return;
	}

	const bool bShouldBePressed = CurrentWeight >= RequiredWeight;

	if (bShouldBePressed && !bIsPressed)
	{
		// Cancel any pending deactivation
		if (GetWorld())
		{
			GetWorld()->GetTimerManager().ClearTimer(DeactivationTimerHandle);
		}

		if (ActivationDelay > 0.0f && GetWorld())
		{
			GetWorld()->GetTimerManager().SetTimer(
				ActivationTimerHandle,
				this,
				&AUWPressurePlate::DoPress,
				ActivationDelay,
				false
			);
		}
		else
		{
			DoPress();
		}
	}
	else if (!bShouldBePressed && bIsPressed)
	{
		// Cancel any pending activation
		if (GetWorld())
		{
			GetWorld()->GetTimerManager().ClearTimer(ActivationTimerHandle);
		}

		if (DeactivationDelay > 0.0f && GetWorld())
		{
			GetWorld()->GetTimerManager().SetTimer(
				DeactivationTimerHandle,
				this,
				&AUWPressurePlate::DoRelease,
				DeactivationDelay,
				false
			);
		}
		else
		{
			DoRelease();
		}
	}
}

void AUWPressurePlate::DoPress()
{
	if (bIsPressed)
	{
		return;
	}

	bIsPressed = true;
	OnPressed.Broadcast(this);
	K2_OnPressed();

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Pressed"));
	Payload.bBoolValue = true;
	Payload.Value = CurrentWeight;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("Pressed")), Payload);

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("PressurePlate %s: Pressed (weight %.1f)"),
		*GetName(), CurrentWeight);
}

void AUWPressurePlate::DoRelease()
{
	if (!bIsPressed)
	{
		return;
	}

	bIsPressed = false;
	OnPlateReleased.Broadcast(this);
	K2_OnReleased();

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Released"));
	Payload.bBoolValue = false;
	Payload.Value = CurrentWeight;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("Released")), Payload);

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("PressurePlate %s: Released (weight %.1f)"),
		*GetName(), CurrentWeight);
}

bool AUWPressurePlate::PassesActorFilter(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	if (!RequiredActorClass)
	{
		// No filter set, accept all actors
		return true;
	}

	return Actor->IsA(RequiredActorClass);
}

void AUWPressurePlate::UpdateVisual(float DeltaTime)
{
	if (!PlateMesh)
	{
		return;
	}

	const float TargetAlpha = bIsPressed ? 1.0f : 0.0f;

	if (!FMath::IsNearlyEqual(CurrentPressAlpha, TargetAlpha, 0.001f))
	{
		CurrentPressAlpha = FMath::FInterpTo(CurrentPressAlpha, TargetAlpha, DeltaTime, PressInterpSpeed);

		FVector NewLocation = InitialMeshLocation;
		NewLocation.Z -= PressDepth * CurrentPressAlpha;
		PlateMesh->SetRelativeLocation(NewLocation);
	}
}

void AUWPressurePlate::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("ForcePress")))
	{
		DoPress();
	}
	else if (SignalName == FName(TEXT("ForceRelease")))
	{
		DoRelease();
	}
}

void AUWPressurePlate::Reset()
{
	Super::Reset();

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(ActivationTimerHandle);
		GetWorld()->GetTimerManager().ClearTimer(DeactivationTimerHandle);
	}

	bIsPressed = false;
	CurrentWeight = 0.0f;
	CurrentPressAlpha = 0.0f;
	OverlappingActors.Empty();

	if (PlateMesh)
	{
		PlateMesh->SetRelativeLocation(InitialMeshLocation);
	}
}
