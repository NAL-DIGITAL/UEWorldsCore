// Copyright NALWorlds Team. All Rights Reserved.

#include "Tycoon/UWCollectorComponent.h"
#include "Building/UWOwnershipComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Economy/UWEconomySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Objects/UWPickup.h"

UUWCollectorComponent::UUWCollectorComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false); // server-only logic, no state to replicate
}

void UUWCollectorComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Bind to every primitive on the owner so any overlap volume triggers collection.
	TArray<UPrimitiveComponent*> Primitives;
	Owner->GetComponents<UPrimitiveComponent>(Primitives);
	for (UPrimitiveComponent* Prim : Primitives)
	{
		if (!Prim || !Prim->GetGenerateOverlapEvents())
		{
			continue;
		}
		Prim->OnComponentBeginOverlap.AddDynamic(this, &UUWCollectorComponent::HandleOverlap);
		BoundComponents.Add(Prim);
	}
}

void UUWCollectorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const TWeakObjectPtr<UPrimitiveComponent>& WeakPrim : BoundComponents)
	{
		if (UPrimitiveComponent* Prim = WeakPrim.Get())
		{
			Prim->OnComponentBeginOverlap.RemoveDynamic(this, &UUWCollectorComponent::HandleOverlap);
		}
	}
	BoundComponents.Reset();

	Super::EndPlay(EndPlayReason);
}

void UUWCollectorComponent::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	AActor* Owner = GetOwner();
	if (!Owner || !OtherActor || OtherActor == Owner)
	{
		return;
	}

	// Server-authoritative: only the authority deposits.
	if (!Owner->HasAuthority())
	{
		return;
	}

	float Amount = 0.f;
	if (!ExtractDepositValue(OtherActor, Amount))
	{
		return;
	}

	const FUniqueNetIdRepl OwnerNetID = ResolveOwnerNetID();
	if (!DepositToPlayer(OwnerNetID, Amount))
	{
		return;
	}

	OnDeposited.Broadcast(OtherActor, Amount);

	if (bDestroyCollectedActor)
	{
		OtherActor->Destroy();
	}
}

UUWOwnershipComponent* UUWCollectorComponent::FindOwnershipComponent() const
{
	AActor* Walker = GetOwner();
	while (Walker)
	{
		if (UUWOwnershipComponent* Found = Walker->FindComponentByClass<UUWOwnershipComponent>())
		{
			return Found;
		}
		Walker = Walker->GetOwner();
	}
	return nullptr;
}

FUniqueNetIdRepl UUWCollectorComponent::ResolveOwnerNetID() const
{
	if (bResolveOwnerByOwnership)
	{
		if (UUWOwnershipComponent* OwnershipComp = FindOwnershipComponent())
		{
			return OwnershipComp->GetOwnerPlayerID();
		}
	}
	return FUniqueNetIdRepl();
}

bool UUWCollectorComponent::ExtractDepositValue(AActor* Source, float& OutValue) const
{
	OutValue = 0.f;
	if (!Source) { return false; }

	// Preferred path: UWPickup carries an Amount that maps to deposit value.
	if (AUWPickup* Pickup = Cast<AUWPickup>(Source))
	{
		// Use MetricValue if the pickup is configured to modify a metric, else fall back to Amount.
		OutValue = Pickup->bModifyMetric ? Pickup->MetricValue : static_cast<float>(Pickup->Amount);
		return OutValue > 0.f;
	}

	// Fallback: any actor that exposes a "DropValue" tag float on overlap could be supported here.
	// For now, reject anything that is not a recognized payload to avoid crediting random props.
	return false;
}

bool UUWCollectorComponent::DepositToPlayer(const FUniqueNetIdRepl& /*NetID*/, float Amount)
{
	if (Amount <= 0.f)
	{
		return false;
	}

	UGameInstance* GameInst = nullptr;
	if (AActor* Owner = GetOwner())
	{
		GameInst = Owner->GetGameInstance();
	}
	if (!GameInst)
	{
		if (UWorld* World = GetWorld())
		{
			GameInst = World->GetGameInstance();
		}
	}
	if (!GameInst)
	{
		return false;
	}

	UUWEconomySubsystem* Economy = GameInst->GetSubsystem<UUWEconomySubsystem>();
	if (!Economy)
	{
		return false;
	}

	// Round up so fractional amounts always credit at least 1 unit.
	const int64 IntAmount = static_cast<int64>(FMath::CeilToFloat(Amount));
	return Economy->AddCurrency(DepositCurrency, IntAmount, EUWTransactionType::Reward);
}
