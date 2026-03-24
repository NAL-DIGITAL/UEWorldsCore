// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWChest.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Inventory/UWLootTable.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWChest::AUWChest()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	ChestMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ChestMesh"));
	ChestMesh->SetupAttachment(Root);
	ChestMesh->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(Root);
	InteractionBox->SetBoxExtent(FVector(120.0f, 120.0f, 100.0f));
	InteractionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionBox->SetGenerateOverlapEvents(true);
}

void AUWChest::BeginPlay()
{
	Super::BeginPlay();
}

void AUWChest::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWChest, bIsOpen);
	DOREPLIFETIME(AUWChest, bLootCollected);
}

void AUWChest::OnRep_IsOpen()
{
	if (bIsOpen)
	{
		OnChestOpened.Broadcast(this, nullptr);
	}
	else
	{
		OnChestClosed.Broadcast(this, nullptr);
	}
}

bool AUWChest::Open(AActor* Opener)
{
	if (!HasAuthority())
	{
		return false;
	}

	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (bIsOpen)
	{
		return false;
	}

	// Check key requirement
	if (bRequiresKey && !RequiredKeyID.IsNone())
	{
		// Signal that a key is required — external systems (inventory) can check
		// For now, we check if the opener has a tag matching the key
		if (const IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Opener))
		{
			FGameplayTagContainer OpenerTags;
			TagInterface->GetOwnedGameplayTags(OpenerTags);

			FGameplayTag KeyTag = FGameplayTag::RequestGameplayTag(FName(*FString::Printf(TEXT("UW.Item.Key.%s"), *RequiredKeyID.ToString())), false);
			if (KeyTag.IsValid() && !OpenerTags.HasTag(KeyTag))
			{
				UE_LOG(LogUWObjects, Verbose, TEXT("Chest %s: %s lacks required key %s"),
					*GetName(), Opener ? *Opener->GetName() : TEXT("NULL"), *RequiredKeyID.ToString());
				return false;
			}
		}
	}

	bIsOpen = true;
	bLootCollected = false;

	// Broadcast events
	OnChestOpened.Broadcast(this, Opener);
	K2_OnChestOpened(Opener);

	// Generate loot
	if (LootTable)
	{
		K2_OnLootGenerated();
	}

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Opened"));
	Payload.bBoolValue = true;
	Payload.Value = 1.0f;
	Payload.RelatedActor = Opener;
	SendSignal(FName(TEXT("Opened")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("Chest %s: Opened by %s"),
		*GetName(), Opener ? *Opener->GetName() : TEXT("NULL"));

	// Schedule auto-close
	if (bAutoClose && AutoCloseDelay > 0.0f)
	{
		GetWorldTimerManager().SetTimer(AutoCloseTimerHandle, this, &AUWChest::HandleAutoClose, AutoCloseDelay, false);
	}

	return true;
}

void AUWChest::Close()
{
	if (!HasAuthority())
	{
		return;
	}

	if (!bIsOpen)
	{
		return;
	}

	bIsOpen = false;

	GetWorldTimerManager().ClearTimer(AutoCloseTimerHandle);

	// Broadcast events
	OnChestClosed.Broadcast(this, nullptr);
	K2_OnChestClosed();

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Closed"));
	Payload.bBoolValue = false;
	Payload.Value = 0.0f;
	SendSignal(FName(TEXT("Closed")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("Chest %s: Closed"), *GetName());

	// Schedule loot respawn
	if (bRespawnsLoot && bLootCollected && RespawnDelay > 0.0f)
	{
		GetWorldTimerManager().SetTimer(LootRespawnTimerHandle, this, &AUWChest::HandleLootRespawn, RespawnDelay, false);
	}
}

TArray<FUWItemStack> AUWChest::GenerateLoot()
{
	if (!LootTable)
	{
		return TArray<FUWItemStack>();
	}

	bLootCollected = true;
	return LootTable->GenerateLoot();
}

void AUWChest::HandleAutoClose()
{
	Close();
}

void AUWChest::HandleLootRespawn()
{
	bLootCollected = false;

	UE_LOG(LogUWObjects, Verbose, TEXT("Chest %s: Loot respawned"), *GetName());
}

bool AUWChest::CanInteract_Implementation(AActor* InInstigator) const
{
	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (bIsOpen)
	{
		return false;
	}

	return true;
}

bool AUWChest::Interact_Implementation(AActor* InInstigator)
{
	return Open(InInstigator);
}

FText AUWChest::GetInteractionText_Implementation() const
{
	if (bIsOpen)
	{
		return FText::FromString(TEXT("(Open)"));
	}

	if (bRequiresKey && !RequiredKeyID.IsNone())
	{
		return FText::Format(FText::FromString(TEXT("Unlock ({0})")), FText::FromName(RequiredKeyID));
	}

	return InteractionPrompt;
}

void AUWChest::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Open")))
	{
		Open(Sender);
	}
	else if (SignalName == FName(TEXT("Close")))
	{
		Close();
	}
	else if (SignalName == FName(TEXT("Toggle")))
	{
		if (bIsOpen)
		{
			Close();
		}
		else
		{
			Open(Sender);
		}
	}
}

void AUWChest::Reset()
{
	Super::Reset();

	bIsOpen = false;
	bLootCollected = false;
	GetWorldTimerManager().ClearTimer(AutoCloseTimerHandle);
	GetWorldTimerManager().ClearTimer(LootRespawnTimerHandle);
	OnChestClosed.Broadcast(this, nullptr);
}
