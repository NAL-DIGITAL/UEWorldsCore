// Copyright NALWorlds Team. All Rights Reserved.

#include "TowerDefense/UWCraftingStation.h"
#include "Inventory/UWItem.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "UWGameplay.h"

AUWCraftingStation::AUWCraftingStation()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	StationMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StationMesh"));
	StationMesh->SetupAttachment(Root);
	StationMesh->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(Root);
	InteractionBox->SetBoxExtent(FVector(150.0f, 150.0f, 150.0f));
	InteractionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionBox->SetGenerateOverlapEvents(true);
}

void AUWCraftingStation::BeginPlay()
{
	Super::BeginPlay();
}

void AUWCraftingStation::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWCraftingStation, CurrentUser);
}

bool AUWCraftingStation::StartUsing(AActor* User)
{
	if (!User || !HasAuthority())
	{
		return false;
	}

	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (IsInUse())
	{
		return false;
	}

	CurrentUser = User;

	K2_OnStationOpened(User);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("StationOpened"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = User;
	SendSignal(FName(TEXT("StationOpened")), Payload);

	UE_LOG(LogUWGameplay, Verbose, TEXT("CraftingStation %s: %s started using"),
		*GetName(), *User->GetName());

	return true;
}

void AUWCraftingStation::StopUsing(AActor* User)
{
	if (!User || !HasAuthority())
	{
		return;
	}

	if (CurrentUser != User)
	{
		return;
	}

	CurrentUser = nullptr;

	K2_OnStationClosed(User);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("StationClosed"));
	Payload.bBoolValue = false;
	Payload.RelatedActor = User;
	SendSignal(FName(TEXT("StationClosed")), Payload);

	UE_LOG(LogUWGameplay, Verbose, TEXT("CraftingStation %s: %s stopped using"),
		*GetName(), *User->GetName());
}

bool AUWCraftingStation::CraftItem(AActor* Crafter, UUWItem* Recipe)
{
	if (!Crafter || !Recipe || !HasAuthority())
	{
		return false;
	}

	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	// Check if the recipe is available at this station
	if (AvailableRecipes.Num() > 0 && !AvailableRecipes.Contains(Recipe))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("CraftingStation %s: Recipe not available at this station"),
			*GetName());
		return false;
	}

	// Check fuel
	if (!HasFuel())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("CraftingStation %s: Insufficient fuel"),
			*GetName());
		return false;
	}

	// Consume fuel
	if (!ConsumeFuel())
	{
		return false;
	}

	// The actual ingredient checking and crafting is delegated to the UWCraftingComponent
	// on the crafter's actor. The station provides the recipe list and speed multiplier.
	UActorComponent* CraftComp = Crafter->GetComponentByClass(
		UActorComponent::StaticClass()); // We need to find UWCraftingComponent

	// Use FindFunction to call CraftItem on the CraftingComponent without hard dependency
	static const FName CraftComponentClassName(TEXT("UWCraftingComponent"));
	UActorComponent* FoundCraftComp = nullptr;
	for (UActorComponent* Comp : Crafter->GetComponents())
	{
		if (Comp && Comp->GetClass()->GetName().Contains(TEXT("CraftingComponent")))
		{
			FoundCraftComp = Comp;
			break;
		}
	}

	if (FoundCraftComp)
	{
		UFunction* CraftFunc = FoundCraftComp->FindFunction(FName(TEXT("CraftItem")));
		if (CraftFunc)
		{
			struct
			{
				UUWItem* TargetItem;
				int32 Count;
				uint8 ReturnValue; // EUWCraftResult
			} Params;
			Params.TargetItem = Recipe;
			Params.Count = 1;
			Params.ReturnValue = 0;
			FoundCraftComp->ProcessEvent(CraftFunc, &Params);

			// Check result (0 = Success)
			if (Params.ReturnValue != 0)
			{
				UE_LOG(LogUWGameplay, Warning, TEXT("CraftingStation %s: Craft failed with result %d"),
					*GetName(), Params.ReturnValue);
				return false;
			}
		}
	}

	OnItemCrafted.Broadcast(this, Crafter, Recipe);
	K2_OnItemCrafted(Crafter, Recipe);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("ItemCrafted"));
	Payload.bBoolValue = true;
	Payload.Value = 1.0f;
	Payload.RelatedActor = Crafter;
	if (StationType.IsValid())
	{
		Payload.Tags.AddTag(StationType);
	}
	SendSignal(FName(TEXT("ItemCrafted")), Payload);

	UE_LOG(LogUWGameplay, Verbose, TEXT("CraftingStation %s: %s crafted %s"),
		*GetName(), *Crafter->GetName(), *Recipe->GetName());

	return true;
}

void AUWCraftingStation::AddFuel(float Amount)
{
	if (!HasAuthority())
	{
		return;
	}

	CurrentFuel = FMath::Clamp(CurrentFuel + Amount, 0.0f, MaxFuel);

	UE_LOG(LogUWGameplay, Verbose, TEXT("CraftingStation %s: Fuel added (%.1f/%.1f)"),
		*GetName(), CurrentFuel, MaxFuel);
}

bool AUWCraftingStation::CanInteract_Implementation(AActor* InInstigator) const
{
	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (IsInUse() && CurrentUser != InInstigator)
	{
		return false;
	}

	return true;
}

bool AUWCraftingStation::Interact_Implementation(AActor* InInstigator)
{
	if (IsInUse() && CurrentUser == InInstigator)
	{
		// Toggle: close the station
		StopUsing(InInstigator);
		return true;
	}

	return StartUsing(InInstigator);
}

FText AUWCraftingStation::GetInteractionText_Implementation() const
{
	if (IsInUse())
	{
		return FText::FromString(TEXT("Close Station"));
	}
	return InteractionPrompt;
}

void AUWCraftingStation::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Activate")))
	{
		Activate();
	}
	else if (SignalName == FName(TEXT("Deactivate")))
	{
		Deactivate();
	}
	else if (SignalName == FName(TEXT("AddFuel")))
	{
		AddFuel(Payload.Value);
	}
}

void AUWCraftingStation::Reset()
{
	Super::Reset();

	if (IsValid(CurrentUser))
	{
		StopUsing(CurrentUser);
	}
	CurrentUser = nullptr;
	CurrentFuel = MaxFuel;
}

bool AUWCraftingStation::ConsumeFuel()
{
	if (!bRequiresFuel)
	{
		return true;
	}

	if (CurrentFuel < FuelPerCraft)
	{
		return false;
	}

	CurrentFuel -= FuelPerCraft;
	return true;
}
