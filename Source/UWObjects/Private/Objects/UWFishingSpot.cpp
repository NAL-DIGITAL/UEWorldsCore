// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWFishingSpot.h"
#include "Objects/UWFishDatabase.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UWObjects.h"

AUWFishingSpot::AUWFishingSpot()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	SpotMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SpotMesh"));
	SpotMesh->SetupAttachment(Root);
	SpotMesh->SetCollisionProfileName(TEXT("BlockAll"));

	CastVolume = CreateDefaultSubobject<USphereComponent>(TEXT("CastVolume"));
	CastVolume->SetupAttachment(Root);
	CastVolume->SetSphereRadius(CastRadius);
	CastVolume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	CastVolume->SetGenerateOverlapEvents(true);
	CastVolume->SetHiddenInGame(true);
}

void AUWFishingSpot::BeginPlay()
{
	Super::BeginPlay();

	// Snapshot initial stock for Reset()
	InitialFishStock = FishStock;
}

void AUWFishingSpot::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Keep sphere radius in sync with CastRadius property
	if (CastVolume)
	{
		CastVolume->SetSphereRadius(CastRadius);
	}
}

// ========== Queries ==========

bool AUWFishingSpot::CanStartFishing(AActor* Fisher) const
{
	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (!FishDatabase)
	{
		return false;
	}

	if (ActiveFishers.Num() >= MaxSimultaneousFishers)
	{
		return false;
	}

	if (!HasStock())
	{
		return false;
	}

	// Check if fisher is within cast range
	if (Fisher)
	{
		const float DistSq = FVector::DistSquared(GetActorLocation(), Fisher->GetActorLocation());
		if (DistSq > FMath::Square(CastRadius))
		{
			return false;
		}
	}

	return true;
}

bool AUWFishingSpot::HasStock() const
{
	if (bInfiniteStock)
	{
		return true;
	}

	// Check if any fish type still has stock
	for (const auto& Pair : FishStock)
	{
		if (Pair.Value > 0)
		{
			return true;
		}
	}

	// If stock map is empty (no stock tracking configured), allow fishing —
	// the designer set bInfiniteStock=false but didn't populate FishStock,
	// so there's nothing to deplete. If they populated it and all reached 0, return false.
	return FishStock.Num() == 0;
}

int32 AUWFishingSpot::GetStockForFish(FName FishID) const
{
	if (bInfiniteStock)
	{
		return -1;
	}

	const int32* Count = FishStock.Find(FishID);
	return Count ? *Count : 0;
}

// ========== Fisher Registration ==========

bool AUWFishingSpot::RegisterFisher(AActor* Fisher)
{
	if (!Fisher)
	{
		return false;
	}

	// Clean up stale references
	ActiveFishers.Remove(nullptr);

	if (ActiveFishers.Num() >= MaxSimultaneousFishers)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("FishingSpot %s: Max fishers reached (%d)"),
			*GetName(), MaxSimultaneousFishers);
		return false;
	}

	ActiveFishers.Add(Fisher);
	UE_LOG(LogUWObjects, Verbose, TEXT("FishingSpot %s: Fisher %s registered (%d/%d)"),
		*GetName(), *Fisher->GetName(), ActiveFishers.Num(), MaxSimultaneousFishers);
	return true;
}

void AUWFishingSpot::UnregisterFisher(AActor* Fisher)
{
	if (Fisher)
	{
		ActiveFishers.Remove(Fisher);
		UE_LOG(LogUWObjects, Verbose, TEXT("FishingSpot %s: Fisher %s unregistered (%d/%d)"),
			*GetName(), *Fisher->GetName(), ActiveFishers.Num(), MaxSimultaneousFishers);
	}
}

bool AUWFishingSpot::SelectFish(FRandomStream& RNG, FUWFishEntry& OutFish)
{
	if (!FishDatabase)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("FishingSpot %s: No FishDatabase assigned"), *GetName());
		return false;
	}

	if (!FishDatabase->SelectRandomFish(RNG, CurrentBait, CurrentTimeOfDay, CurrentWeather, OutFish))
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("FishingSpot %s: No fish available for current conditions"), *GetName());
		return false;
	}

	// Check stock for the selected fish (if not infinite)
	if (!bInfiniteStock)
	{
		const int32* Stock = FishStock.Find(OutFish.FishID);
		if (Stock && *Stock <= 0)
		{
			// This specific fish is out of stock — try to find another
			// Get all available fish and try each one
			TArray<FUWFishEntry> Available = FishDatabase->GetAvailableFish(CurrentBait, CurrentTimeOfDay, CurrentWeather);
			for (const FUWFishEntry& Candidate : Available)
			{
				const int32* CandidateStock = FishStock.Find(Candidate.FishID);
				if (!CandidateStock || *CandidateStock > 0)
				{
					OutFish = Candidate;
					return true;
				}
			}

			// All available fish are out of stock
			UE_LOG(LogUWObjects, Verbose, TEXT("FishingSpot %s: All matching fish are out of stock"), *GetName());
			return false;
		}
	}

	return true;
}

void AUWFishingSpot::NotifyFishCaught(AActor* Fisher, const FUWFishEntry& CaughtFish)
{
	// Decrement stock
	if (!bInfiniteStock)
	{
		int32* Stock = FishStock.Find(CaughtFish.FishID);
		if (Stock)
		{
			*Stock = FMath::Max(0, *Stock - 1);
		}
	}

	// Broadcast delegate
	OnFishCaught.Broadcast(this, Fisher, CaughtFish.FishID);
	K2_OnFishCaught(Fisher, CaughtFish.FishID);

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("FishCaught"));
	Payload.RelatedActor = Fisher;
	Payload.CustomStrings.Add(FName(TEXT("FishID")), CaughtFish.FishID.ToString());
	Payload.CustomStrings.Add(FName(TEXT("Rarity")), StaticEnum<EUWFishRarity>()->GetNameStringByValue(static_cast<int64>(CaughtFish.Rarity)));
	Payload.Value = static_cast<float>(CaughtFish.BaseValue);
	SendSignal(FName(TEXT("FishCaught")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("FishingSpot %s: %s caught '%s' by %s"),
		*GetName(), *CaughtFish.DisplayName.ToString(), *CaughtFish.FishID.ToString(),
		Fisher ? *Fisher->GetName() : TEXT("NULL"));

	// Check if stock is depleted
	CheckDepletion();
}

// ========== Signals ==========

void AUWFishingSpot::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Restock")))
	{
		Restock();
	}
	else if (SignalName == FName(TEXT("SetBait")))
	{
		const FString* BaitStr = Payload.CustomStrings.Find(FName(TEXT("Bait")));
		if (BaitStr && !BaitStr->IsEmpty())
		{
			CurrentBait = FName(**BaitStr);
		}
	}
	else if (SignalName == FName(TEXT("SetTimeOfDay")))
	{
		const FString* TimeStr = Payload.CustomStrings.Find(FName(TEXT("TimeOfDay")));
		if (TimeStr && !TimeStr->IsEmpty())
		{
			CurrentTimeOfDay = FName(**TimeStr);
		}
	}
	else if (SignalName == FName(TEXT("SetWeather")))
	{
		const FString* WeatherStr = Payload.CustomStrings.Find(FName(TEXT("Weather")));
		if (WeatherStr && !WeatherStr->IsEmpty())
		{
			CurrentWeather = FName(**WeatherStr);
		}
	}
}

void AUWFishingSpot::Reset()
{
	Super::Reset();

	ActiveFishers.Empty();
	Restock();
}

// ========== Internal ==========

void AUWFishingSpot::Restock()
{
	FishStock = InitialFishStock;
	K2_OnRestocked();

	UE_LOG(LogUWObjects, Verbose, TEXT("FishingSpot %s: Restocked (%d fish types)"),
		*GetName(), FishStock.Num());
}

void AUWFishingSpot::CheckDepletion()
{
	if (bInfiniteStock)
	{
		return;
	}

	if (!HasStock())
	{
		OnSpotDepleted.Broadcast(this);
		K2_OnSpotDepleted();

		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("SpotDepleted"));
		Payload.RelatedActor = this;
		SendSignal(FName(TEXT("SpotDepleted")), Payload);

		UE_LOG(LogUWObjects, Verbose, TEXT("FishingSpot %s: Stock depleted"), *GetName());
	}
}
