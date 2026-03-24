// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWSprinkler.h"
#include "Objects/UWFarmPlot.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "UWObjects.h"

AUWSprinkler::AUWSprinkler()
{
	PrimaryActorTick.bCanEverTick = false; // Uses timer instead of tick for efficiency
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	SprinklerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SprinklerMesh"));
	SprinklerMesh->SetupAttachment(Root);
	SprinklerMesh->SetCollisionProfileName(TEXT("BlockAll"));

	WaterRadiusSphere = CreateDefaultSubobject<USphereComponent>(TEXT("WaterRadiusSphere"));
	WaterRadiusSphere->SetupAttachment(Root);
	WaterRadiusSphere->SetSphereRadius(500.0f);
	WaterRadiusSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WaterRadiusSphere->SetHiddenInGame(true);
	WaterRadiusSphere->ShapeColor = FColor::Cyan;
}

void AUWSprinkler::BeginPlay()
{
	Super::BeginPlay();

	// Sync the debug sphere to the configured radius
	WaterRadiusSphere->SetSphereRadius(WaterRadius);

	// Initialize water capacity
	if (WaterCapacity > 0.0f)
	{
		CurrentWater = WaterCapacity;
	}

	if (bStartActive && HasAuthority())
	{
		ActivateSprinkler();
	}
}

void AUWSprinkler::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWSprinkler, bActive);
	DOREPLIFETIME(AUWSprinkler, CurrentWater);
}

// ========== Control ==========

void AUWSprinkler::ActivateSprinkler()
{
	if (IsDisabled())
	{
		return;
	}

	if (bActive)
	{
		return;
	}

	// Check if we have water (only matters when capacity is finite)
	if (WaterCapacity > 0.0f && CurrentWater <= 0.0f)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("Sprinkler %s: Cannot activate — water tank empty"), *GetName());
		return;
	}

	bActive = true;
	StartWateringTimer();
	K2_OnSprinklerToggled(true);

	UE_LOG(LogUWObjects, Verbose, TEXT("Sprinkler %s: Activated"), *GetName());
}

void AUWSprinkler::DeactivateSprinkler()
{
	if (!bActive)
	{
		return;
	}

	bActive = false;
	StopWateringTimer();
	K2_OnSprinklerToggled(false);

	UE_LOG(LogUWObjects, Verbose, TEXT("Sprinkler %s: Deactivated"), *GetName());
}

void AUWSprinkler::ToggleSprinkler()
{
	if (bActive)
	{
		DeactivateSprinkler();
	}
	else
	{
		ActivateSprinkler();
	}
}

void AUWSprinkler::Refill()
{
	if (WaterCapacity > 0.0f)
	{
		CurrentWater = WaterCapacity;
		UE_LOG(LogUWObjects, Verbose, TEXT("Sprinkler %s: Refilled to full (%.1f)"), *GetName(), CurrentWater);
	}
}

void AUWSprinkler::RefillAmount(float Amount)
{
	if (WaterCapacity > 0.0f && Amount > 0.0f)
	{
		CurrentWater = FMath::Min(CurrentWater + Amount, WaterCapacity);
		UE_LOG(LogUWObjects, Verbose, TEXT("Sprinkler %s: Refilled +%.1f (now %.1f)"), *GetName(), Amount, CurrentWater);
	}
}

float AUWSprinkler::GetWaterPercent() const
{
	if (WaterCapacity <= 0.0f)
	{
		return 1.0f; // Infinite water = always full
	}
	return FMath::Clamp(CurrentWater / WaterCapacity, 0.0f, 1.0f);
}

// ========== Signals ==========

void AUWSprinkler::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Activate")))
	{
		ActivateSprinkler();
	}
	else if (SignalName == FName(TEXT("Deactivate")))
	{
		DeactivateSprinkler();
	}
	else if (SignalName == FName(TEXT("Toggle")))
	{
		ToggleSprinkler();
	}
	else if (SignalName == FName(TEXT("Refill")))
	{
		if (Payload.Value > 0.0f)
		{
			RefillAmount(Payload.Value);
		}
		else
		{
			Refill();
		}
	}
}

void AUWSprinkler::Reset()
{
	Super::Reset();

	DeactivateSprinkler();

	if (WaterCapacity > 0.0f)
	{
		CurrentWater = WaterCapacity;
	}

	if (bStartActive)
	{
		ActivateSprinkler();
	}
}

// ========== Replication ==========

void AUWSprinkler::OnRep_Active()
{
	K2_OnSprinklerToggled(bActive);
}

// ========== Internal ==========

void AUWSprinkler::DoWateringCycle()
{
	if (!HasAuthority() || !bActive)
	{
		return;
	}

	// Check remaining water
	if (WaterCapacity > 0.0f && CurrentWater <= 0.0f)
	{
		DeactivateSprinkler();

		OnWaterEmpty.Broadcast(this);
		K2_OnWaterEmpty();

		FUWSignalPayload EmptyPayload;
		EmptyPayload.SignalName = FName(TEXT("OnWaterEmpty"));
		EmptyPayload.RelatedActor = this;
		SendSignal(FName(TEXT("OnWaterEmpty")), EmptyPayload);

		UE_LOG(LogUWObjects, Verbose, TEXT("Sprinkler %s: Water tank empty, deactivating"), *GetName());
		return;
	}

	TArray<AUWFarmPlot*> Plots = FindPlotsInRadius();
	int32 PlotsWatered = 0;

	for (AUWFarmPlot* Plot : Plots)
	{
		if (!Plot)
		{
			continue;
		}

		// Only water plots that have crops (don't waste water on empty plots)
		if (Plot->HasCrop())
		{
			Plot->Water(WaterAmount);
			PlotsWatered++;

			// Consume water from tank
			if (WaterCapacity > 0.0f)
			{
				CurrentWater = FMath::Max(0.0f, CurrentWater - WaterAmount);
				if (CurrentWater <= 0.0f)
				{
					// Will handle deactivation at the start of the next cycle
					break;
				}
			}
		}
	}

	if (PlotsWatered > 0)
	{
		OnWatering.Broadcast(this, PlotsWatered);
		K2_OnWateringCycle(PlotsWatered);

		FUWSignalPayload WateringPayload;
		WateringPayload.SignalName = FName(TEXT("OnWatering"));
		WateringPayload.Value = static_cast<float>(PlotsWatered);
		WateringPayload.RelatedActor = this;
		SendSignal(FName(TEXT("OnWatering")), WateringPayload);

		UE_LOG(LogUWObjects, Verbose, TEXT("Sprinkler %s: Watered %d plots (%.1f water remaining)"),
			*GetName(), PlotsWatered, WaterCapacity > 0.0f ? CurrentWater : -1.0f);
	}
}

void AUWSprinkler::StartWateringTimer()
{
	if (!GetWorld())
	{
		return;
	}

	StopWateringTimer();

	GetWorld()->GetTimerManager().SetTimer(
		WateringTimerHandle,
		this,
		&AUWSprinkler::DoWateringCycle,
		WaterInterval,
		true, // Looping
		0.0f  // First delay = 0 (water immediately on activation)
	);
}

void AUWSprinkler::StopWateringTimer()
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(WateringTimerHandle);
	}
}

TArray<AUWFarmPlot*> AUWSprinkler::FindPlotsInRadius() const
{
	TArray<AUWFarmPlot*> Result;

	if (!GetWorld())
	{
		return Result;
	}

	const FVector Origin = GetActorLocation();
	const float RadiusSq = WaterRadius * WaterRadius;

	for (TActorIterator<AUWFarmPlot> It(GetWorld()); It; ++It)
	{
		AUWFarmPlot* Plot = *It;
		if (Plot && FVector::DistSquared(Origin, Plot->GetActorLocation()) <= RadiusSq)
		{
			Result.Add(Plot);
		}
	}

	return Result;
}
