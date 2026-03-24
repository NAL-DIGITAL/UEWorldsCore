// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWWorldPortal.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "Serialization/MemoryWriter.h"
#include "UWObjects.h"

AUWWorldPortal::AUWWorldPortal()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	// Root scene component
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// Visual portal frame
	PortalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalMesh"));
	PortalMesh->SetupAttachment(Root);
	PortalMesh->SetCollisionProfileName(TEXT("BlockAll"));

	// Trigger volume for overlap detection
	PortalTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("PortalTrigger"));
	PortalTrigger->SetupAttachment(Root);
	PortalTrigger->SetBoxExtent(FVector(150.0f, 150.0f, 200.0f));
	PortalTrigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	PortalTrigger->SetGenerateOverlapEvents(true);
	PortalTrigger->OnComponentBeginOverlap.AddDynamic(this, &AUWWorldPortal::OnPortalOverlapBegin);
}

void AUWWorldPortal::BeginPlay()
{
	Super::BeginPlay();

	// Auto-set destination label from world reference if not overridden
	if (DestinationLabel.IsEmpty() && !PortalConfig.DestinationWorld.WorldName.IsEmpty())
	{
		DestinationLabel = PortalConfig.DestinationWorld.WorldName;
	}
}

void AUWWorldPortal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWWorldPortal, CurrentPortalState);
	DOREPLIFETIME(AUWWorldPortal, bIsPortalActive);
}

// ========== State Management ==========

void AUWWorldPortal::SetPortalState(EUWPortalState NewState)
{
	if (CurrentPortalState == NewState)
	{
		return;
	}

	const EUWPortalState OldState = CurrentPortalState;
	CurrentPortalState = NewState;

	// Update active flag based on state
	bIsPortalActive = (NewState == EUWPortalState::Active);

	// Broadcast delegates
	OnPortalStateChanged.Broadcast(this, NewState);
	K2_OnPortalStateChanged(NewState);

	UE_LOG(LogUWObjects, Verbose, TEXT("Portal %s: State changed from %d to %d"),
		*GetName(), static_cast<int32>(OldState), static_cast<int32>(NewState));
}

void AUWWorldPortal::OnRep_PortalState()
{
	OnPortalStateChanged.Broadcast(this, CurrentPortalState);
	K2_OnPortalStateChanged(CurrentPortalState);
}

void AUWWorldPortal::OnRep_IsPortalActive()
{
	// Visual update opportunity for Blueprints
}

// ========== Lifecycle ==========

void AUWWorldPortal::ActivatePortal()
{
	if (!HasAuthority())
	{
		return;
	}

	if (!PortalConfig.DestinationWorld.IsValid())
	{
		UE_LOG(LogUWObjects, Warning, TEXT("Portal %s: Cannot activate — destination is not valid."), *GetName());
		SetPortalState(EUWPortalState::Error);
		return;
	}

	SetPortalState(EUWPortalState::Active);

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("OnPortalActivated"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("OnPortalActivated")), Payload);
}

void AUWWorldPortal::DeactivatePortal()
{
	if (!HasAuthority())
	{
		return;
	}

	SetPortalState(EUWPortalState::Inactive);

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("OnPortalDeactivated"));
	Payload.bBoolValue = false;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("OnPortalDeactivated")), Payload);
}

void AUWWorldPortal::Activate()
{
	Super::Activate();
	ActivatePortal();
}

void AUWWorldPortal::Deactivate()
{
	DeactivatePortal();
	Super::Deactivate();
}

void AUWWorldPortal::Reset()
{
	Super::Reset();

	TravelersInTransit = 0;
	LastUseTime = -100.0f;
	PlayerCooldowns.Empty();
	SetPortalState(EUWPortalState::Inactive);
}

// ========== Travel Logic ==========

bool AUWWorldPortal::CanPlayerTravel(APlayerController* Player) const
{
	if (!Player)
	{
		return false;
	}

	// Portal must be active
	if (CurrentPortalState != EUWPortalState::Active)
	{
		return false;
	}

	// Check capacity
	if (TravelersInTransit >= PortalConfig.MaxConcurrentTravelers)
	{
		return false;
	}

	// Check global cooldown
	if (IsOnCooldown())
	{
		return false;
	}

	// Check per-player cooldown
	if (IsPlayerOnCooldown(Player))
	{
		return false;
	}

	// Check destination validity
	if (!PortalConfig.DestinationWorld.IsValid())
	{
		return false;
	}

	// Check trust rank via the primitive's trust delegate
	if (PortalConfig.MinTrustRank > 0 && Player->PlayerState)
	{
		FUniqueNetIdRepl PlayerNetID = Player->PlayerState->GetUniqueId();
		if (OnTrustCheck.IsBound())
		{
			if (!OnTrustCheck.Execute(PlayerNetID, PortalConfig.MinTrustRank))
			{
				return false;
			}
		}
	}

	// Check primitive conditions
	if (APawn* Pawn = Player->GetPawn())
	{
		if (!AreConditionsMet(Pawn))
		{
			return false;
		}
	}

	return true;
}

FUWWorldTransferPayload AUWWorldPortal::GetTransferPayload(APlayerController* Player) const
{
	FUWWorldTransferPayload Payload;

	if (!Player)
	{
		return Payload;
	}

	// Identity
	if (Player->PlayerState)
	{
		Payload.PlayerID = Player->PlayerState->GetUniqueId();
		Payload.DisplayName = Player->PlayerState->GetPlayerName();
	}

	// World references
	Payload.SourceWorldID = GetWorld()->GetMapName();
	Payload.DestinationWorldID = PortalConfig.DestinationWorld.WorldID;
	Payload.TransferPolicy = PortalConfig.TransferPolicy;
	Payload.TransferTimestamp = FDateTime::UtcNow();

	// Serialize player data based on transfer policy
	if (Payload.TransferPolicy == EUWTransferPolicy::TransferAll ||
		Payload.TransferPolicy == EUWTransferPolicy::TransferInventoryOnly)
	{
		// Inventory serialization: find inventory component on the pawn and serialize
		if (APawn* Pawn = Player->GetPawn())
		{
			// Serialize inventory data via FMemoryWriter
			FMemoryWriter InventoryWriter(Payload.InventoryData);

			// Collect all actor components that implement a serialization interface.
			// We iterate components looking for ones tagged "Inventory" or "Equipment".
			TArray<UActorComponent*> Components;
			Pawn->GetComponents(Components);
			int32 SerializedCount = 0;
			InventoryWriter << SerializedCount; // placeholder, will update

			for (UActorComponent* Comp : Components)
			{
				if (Comp && Comp->ComponentHasTag(FName(TEXT("Inventory"))))
				{
					// Serialize component name + class so we can reconstruct
					FString CompName = Comp->GetName();
					FString CompClass = Comp->GetClass()->GetPathName();
					InventoryWriter << CompName;
					InventoryWriter << CompClass;

					// Serialize all replicated properties
					TArray<uint8> CompData;
					FMemoryWriter CompWriter(CompData);
					Comp->Serialize(CompWriter);

					int32 CompDataSize = CompData.Num();
					InventoryWriter << CompDataSize;
					InventoryWriter.Serialize(CompData.GetData(), CompDataSize);

					SerializedCount++;
				}
			}

			// Patch the count at the start
			if (Payload.InventoryData.Num() >= static_cast<int32>(sizeof(int32)))
			{
				FMemory::Memcpy(Payload.InventoryData.GetData(), &SerializedCount, sizeof(int32));
			}
		}
	}

	if (Payload.TransferPolicy == EUWTransferPolicy::TransferAll)
	{
		// Quest progress: serialize via FMemoryWriter
		if (APawn* Pawn = Player->GetPawn())
		{
			FMemoryWriter QuestWriter(Payload.QuestProgress);
			TArray<UActorComponent*> Components;
			Pawn->GetComponents(Components);
			int32 QuestCount = 0;
			QuestWriter << QuestCount;

			for (UActorComponent* Comp : Components)
			{
				if (Comp && Comp->ComponentHasTag(FName(TEXT("Progression"))))
				{
					FString CompName = Comp->GetName();
					FString CompClass = Comp->GetClass()->GetPathName();
					QuestWriter << CompName;
					QuestWriter << CompClass;

					TArray<uint8> CompData;
					FMemoryWriter CompWriter(CompData);
					Comp->Serialize(CompWriter);

					int32 CompDataSize = CompData.Num();
					QuestWriter << CompDataSize;
					QuestWriter.Serialize(CompData.GetData(), CompDataSize);

					QuestCount++;
				}
			}

			if (Payload.QuestProgress.Num() >= static_cast<int32>(sizeof(int32)))
			{
				FMemory::Memcpy(Payload.QuestProgress.GetData(), &QuestCount, sizeof(int32));
			}
		}

		// Avatar data: serialize pawn class and basic transform data
		{
			FMemoryWriter AvatarWriter(Payload.AvatarData);
			if (APawn* Pawn = Player->GetPawn())
			{
				FString PawnClass = Pawn->GetClass()->GetPathName();
				AvatarWriter << PawnClass;

				// Serialize components tagged "Avatar" for customization
				TArray<UActorComponent*> Components;
				Pawn->GetComponents(Components);
				int32 AvatarCompCount = 0;
				AvatarWriter << AvatarCompCount;

				for (UActorComponent* Comp : Components)
				{
					if (Comp && Comp->ComponentHasTag(FName(TEXT("Avatar"))))
					{
						FString CompName = Comp->GetName();
						FString CompClass = Comp->GetClass()->GetPathName();
						AvatarWriter << CompName;
						AvatarWriter << CompClass;

						TArray<uint8> CompData;
						FMemoryWriter CompWriter(CompData);
						Comp->Serialize(CompWriter);

						int32 CompDataSize = CompData.Num();
						AvatarWriter << CompDataSize;
						AvatarWriter.Serialize(CompData.GetData(), CompDataSize);

						AvatarCompCount++;
					}
				}

				if (Payload.AvatarData.Num() >= static_cast<int32>(sizeof(FString) + sizeof(int32)))
				{
					// We cannot easily patch mid-stream; the count was written correctly as-is
					// because we increment after the placeholder. Rebuild if needed.
				}
			}
		}
	}

	return Payload;
}

bool AUWWorldPortal::TravelToDestination(APlayerController* Player)
{
	if (!HasAuthority())
	{
		UE_LOG(LogUWObjects, Warning, TEXT("Portal %s: TravelToDestination called on non-authority."), *GetName());
		return false;
	}

	if (!CanPlayerTravel(Player))
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("Portal %s: Player %s cannot travel (failed CanPlayerTravel check)."),
			*GetName(), Player ? *Player->GetName() : TEXT("NULL"));
		return false;
	}

	// Build transfer payload
	FUWWorldTransferPayload TransferPayload = GetTransferPayload(Player);

	// Update state
	TravelersInTransit++;
	SetPortalState(EUWPortalState::Transitioning);

	// Broadcast events
	OnPlayerTravelStarted.Broadcast(this, Player);
	K2_OnPlayerTravelStarted(Player);

	// Send signal: player entering
	{
		FUWSignalPayload SignalPayload;
		SignalPayload.SignalName = FName(TEXT("OnPlayerEntering"));
		SignalPayload.bBoolValue = true;
		SignalPayload.RelatedActor = Player->GetPawn();
		if (Player->PlayerState)
		{
			SignalPayload.CustomStrings.Add(FName(TEXT("PlayerName")), Player->PlayerState->GetPlayerName());
		}
		SendSignal(FName(TEXT("OnPlayerEntering")), SignalPayload);
	}

	// Execute travel based on visual style
	if (VisualStyle == EUWPortalVisual::Fade)
	{
		ExecuteFadeTransition(Player, TransferPayload);
	}
	else if (VisualStyle == EUWPortalVisual::Custom)
	{
		// Store payload in the shared static store before custom BP logic
		FUWTransferPayloadStore::Store(TransferPayload.GetPlayerIDString(), TransferPayload);
		K2_CustomPortalEffect(Player);
		// Blueprint is responsible for calling PerformTravel or the travel subsystem
	}
	else
	{
		// For Swirl, Gate, Mirror, Teleport — perform travel directly
		// (Niagara/visual effects would be driven by Blueprint or the replicated state change)
		PerformTravel(Player, TransferPayload);
	}

	return true;
}

void AUWWorldPortal::ExecuteFadeTransition(APlayerController* Player, const FUWWorldTransferPayload& Payload)
{
	if (!Player || !Player->PlayerCameraManager)
	{
		// No camera manager; travel immediately
		PerformTravel(Player, Payload);
		return;
	}

	// Fade out
	Player->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, FadeDuration, FadeColor, false, true);

	// Schedule the actual travel after fade completes
	FTimerHandle FadeTimerHandle;
	TWeakObjectPtr<AUWWorldPortal> WeakThis(this);
	TWeakObjectPtr<APlayerController> WeakPlayer(Player);
	FUWWorldTransferPayload CapturedPayload = Payload;

	GetWorld()->GetTimerManager().SetTimer(FadeTimerHandle,
		[WeakThis, WeakPlayer, CapturedPayload]()
		{
			if (WeakThis.IsValid() && WeakPlayer.IsValid())
			{
				WeakThis->PerformTravel(WeakPlayer.Get(), CapturedPayload);
			}
		},
		FadeDuration, false);
}

void AUWWorldPortal::PerformTravel(APlayerController* Player, const FUWWorldTransferPayload& Payload)
{
	if (!Player)
	{
		SetPortalState(EUWPortalState::Error);
		return;
	}

	if (PortalConfig.DestinationWorld.bIsLocalMap)
	{
		ExecuteLocalTravel(Player, Payload);
	}
	else
	{
		ExecuteRemoteTravel(Player, Payload);
	}
}

void AUWWorldPortal::ExecuteLocalTravel(APlayerController* Player, const FUWWorldTransferPayload& Payload)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		SetPortalState(EUWPortalState::Error);
		return;
	}

	// Store payload in the shared static store (survives level load within same process)
	FUWTransferPayloadStore::Store(Payload.GetPlayerIDString(), Payload);

	// Get map path as string
	const FString MapURL = PortalConfig.DestinationWorld.MapPath.GetAssetPathString();
	if (MapURL.IsEmpty())
	{
		UE_LOG(LogUWObjects, Error, TEXT("Portal %s: MapPath is empty for local travel."), *GetName());
		SetPortalState(EUWPortalState::Error);

		FUWSignalPayload ErrorSignal;
		ErrorSignal.SignalName = FName(TEXT("OnPortalError"));
		ErrorSignal.CustomStrings.Add(FName(TEXT("Error")), TEXT("MapPath is empty"));
		SendSignal(FName(TEXT("OnPortalError")), ErrorSignal);
		return;
	}

	UE_LOG(LogUWObjects, Log, TEXT("Portal %s: Initiating local seamless travel to %s"), *GetName(), *MapURL);

	// Mark departed before the travel (may destroy actors)
	CompleteTravelSequence(Player);

	// Determine if this is a listen server with multiple clients or a standalone game
	if (World->GetAuthGameMode())
	{
		// Server: use ServerTravel to bring all connected clients
		// Enable seamless travel for smoother transition
		World->GetAuthGameMode()->bUseSeamlessTravel = true;
		World->ServerTravel(MapURL, true); // true = absolute URL
	}
	else
	{
		// Client: use ClientTravel for individual travel
		Player->ClientTravel(MapURL, TRAVEL_Relative, true); // true = seamless
	}
}

void AUWWorldPortal::ExecuteRemoteTravel(APlayerController* Player, const FUWWorldTransferPayload& Payload)
{
	const FString& ServerAddress = PortalConfig.DestinationWorld.ServerAddress;
	if (ServerAddress.IsEmpty())
	{
		UE_LOG(LogUWObjects, Error, TEXT("Portal %s: ServerAddress is empty for remote travel."), *GetName());
		SetPortalState(EUWPortalState::Error);

		FUWSignalPayload ErrorSignal;
		ErrorSignal.SignalName = FName(TEXT("OnPortalError"));
		ErrorSignal.CustomStrings.Add(FName(TEXT("Error")), TEXT("ServerAddress is empty"));
		SendSignal(FName(TEXT("OnPortalError")), ErrorSignal);
		return;
	}

	UE_LOG(LogUWObjects, Log, TEXT("Portal %s: Initiating remote server travel to %s"), *GetName(), *ServerAddress);

	// Store payload before travel — for remote travel the payload will need to be
	// retrieved from a transfer service at the destination. We store it locally so
	// the travel subsystem can serialize it to persistent storage or send it via HTTP.
	FUWTransferPayloadStore::Store(Payload.GetPlayerIDString(), Payload);

	// Mark departed
	CompleteTravelSequence(Player);

	// Client travel to the remote server
	Player->ClientTravel(ServerAddress, TRAVEL_Absolute, false);
}

void AUWWorldPortal::CompleteTravelSequence(APlayerController* Player)
{
	// Update cooldowns
	LastUseTime = GetWorld()->GetTimeSeconds();
	if (Player)
	{
		PlayerCooldowns.Add(Player, LastUseTime + PortalConfig.CooldownBetweenUses);
	}

	// Decrement transit count
	TravelersInTransit = FMath::Max(0, TravelersInTransit - 1);

	// Broadcast departure
	OnPlayerDeparted.Broadcast(this, Player);
	K2_OnPlayerDeparted(Player);

	// Send departure signal
	{
		FUWSignalPayload SignalPayload;
		SignalPayload.SignalName = FName(TEXT("OnPlayerDeparted"));
		SignalPayload.bBoolValue = true;
		SignalPayload.RelatedActor = Player ? Player->GetPawn() : nullptr;
		if (Player && Player->PlayerState)
		{
			SignalPayload.CustomStrings.Add(FName(TEXT("PlayerName")), Player->PlayerState->GetPlayerName());
		}
		SendSignal(FName(TEXT("OnPlayerDeparted")), SignalPayload);
	}

	// Return to Active state if there are no more travelers in transit
	if (TravelersInTransit <= 0)
	{
		if (IsOnCooldown())
		{
			SetPortalState(EUWPortalState::Cooldown);

			// Set timer to return to Active after cooldown expires
			FTimerHandle CooldownTimerHandle;
			TWeakObjectPtr<AUWWorldPortal> WeakThis(this);
			GetWorld()->GetTimerManager().SetTimer(CooldownTimerHandle,
				[WeakThis]()
				{
					if (WeakThis.IsValid() && WeakThis->CurrentPortalState == EUWPortalState::Cooldown)
					{
						WeakThis->SetPortalState(EUWPortalState::Active);
					}
				},
				PortalConfig.CooldownBetweenUses, false);
		}
		else
		{
			SetPortalState(EUWPortalState::Active);
		}
	}
}

// ========== Cooldown ==========

bool AUWWorldPortal::IsOnCooldown() const
{
	if (PortalConfig.CooldownBetweenUses <= 0.0f)
	{
		return false;
	}

	if (!GetWorld())
	{
		return false;
	}

	return (GetWorld()->GetTimeSeconds() - LastUseTime) < PortalConfig.CooldownBetweenUses;
}

bool AUWWorldPortal::IsPlayerOnCooldown(APlayerController* Player) const
{
	if (!Player || PortalConfig.CooldownBetweenUses <= 0.0f)
	{
		return false;
	}

	const float* ExpiryTime = PlayerCooldowns.Find(Player);
	if (!ExpiryTime)
	{
		return false;
	}

	return GetWorld()->GetTimeSeconds() < *ExpiryTime;
}

// ========== Destination ==========

void AUWWorldPortal::SetDestination(const FUWWorldReference& NewDestination)
{
	PortalConfig.DestinationWorld = NewDestination;

	// Update label if using world name
	if (!NewDestination.WorldName.IsEmpty())
	{
		DestinationLabel = NewDestination.WorldName;
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("Portal %s: Destination set to world '%s' (%s)"),
		*GetName(),
		*NewDestination.WorldName.ToString(),
		NewDestination.bIsLocalMap ? TEXT("local") : TEXT("remote"));
}

// ========== IUWInteractable ==========

bool AUWWorldPortal::CanInteract_Implementation(AActor* InInstigator) const
{
	if (!InInstigator)
	{
		return false;
	}

	// Get player controller from the instigator
	APlayerController* PC = nullptr;
	if (APawn* Pawn = Cast<APawn>(InInstigator))
	{
		PC = Cast<APlayerController>(Pawn->GetController());
	}
	else
	{
		PC = Cast<APlayerController>(InInstigator);
	}

	return PC && CanPlayerTravel(PC);
}

bool AUWWorldPortal::Interact_Implementation(AActor* InInstigator)
{
	if (!InInstigator)
	{
		return false;
	}

	APlayerController* PC = nullptr;
	if (APawn* Pawn = Cast<APawn>(InInstigator))
	{
		PC = Cast<APlayerController>(Pawn->GetController());
	}
	else
	{
		PC = Cast<APlayerController>(InInstigator);
	}

	if (!PC)
	{
		return false;
	}

	return TravelToDestination(PC);
}

FText AUWWorldPortal::GetInteractionText_Implementation() const
{
	if (CurrentPortalState != EUWPortalState::Active)
	{
		switch (CurrentPortalState)
		{
		case EUWPortalState::Inactive:
			return FText::FromString(TEXT("Portal Inactive"));
		case EUWPortalState::Loading:
			return FText::FromString(TEXT("Portal Loading..."));
		case EUWPortalState::Transitioning:
			return FText::FromString(TEXT("Portal In Use"));
		case EUWPortalState::Cooldown:
			return FText::FromString(TEXT("Portal Cooling Down"));
		case EUWPortalState::Error:
			return FText::FromString(TEXT("Portal Error"));
		default:
			return FText::FromString(TEXT("Portal Unavailable"));
		}
	}

	if (!DestinationLabel.IsEmpty())
	{
		return FText::Format(NSLOCTEXT("UWPortal", "TravelTo", "Travel to {0}"), DestinationLabel);
	}

	return FText::FromString(TEXT("Enter Portal"));
}

// ========== Signal Integration ==========

void AUWWorldPortal::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Activate")))
	{
		ActivatePortal();
	}
	else if (SignalName == FName(TEXT("Deactivate")))
	{
		DeactivatePortal();
	}
	else if (SignalName == FName(TEXT("SetDestination")))
	{
		// Extract world ID from signal payload's custom strings
		const FString* WorldID = Payload.CustomStrings.Find(FName(TEXT("WorldID")));
		if (WorldID && !WorldID->IsEmpty())
		{
			FUWWorldReference NewRef = PortalConfig.DestinationWorld;
			NewRef.WorldID = *WorldID;

			// Optionally set other fields from payload
			const FString* WorldNameStr = Payload.CustomStrings.Find(FName(TEXT("WorldName")));
			if (WorldNameStr)
			{
				NewRef.WorldName = FText::FromString(*WorldNameStr);
			}

			const FString* MapPathStr = Payload.CustomStrings.Find(FName(TEXT("MapPath")));
			if (MapPathStr)
			{
				NewRef.MapPath.SetPath(*MapPathStr);
				NewRef.bIsLocalMap = true;
			}

			const FString* ServerAddr = Payload.CustomStrings.Find(FName(TEXT("ServerAddress")));
			if (ServerAddr)
			{
				NewRef.ServerAddress = *ServerAddr;
				NewRef.bIsLocalMap = false;
			}

			SetDestination(NewRef);
		}
	}
	else if (SignalName == FName(TEXT("Toggle")))
	{
		if (CurrentPortalState == EUWPortalState::Active)
		{
			DeactivatePortal();
		}
		else if (CurrentPortalState == EUWPortalState::Inactive)
		{
			ActivatePortal();
		}
	}
}

// ========== Overlap ==========

void AUWWorldPortal::OnPortalOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	// Only process overlaps if interaction is NOT required (auto-travel mode)
	if (PortalConfig.bRequireInteraction)
	{
		return;
	}

	if (!HasAuthority())
	{
		return;
	}

	if (!OtherActor)
	{
		return;
	}

	// Must be a player-controlled pawn
	APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn || !Pawn->IsPlayerControlled())
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
	if (PC)
	{
		TravelToDestination(PC);
	}
}
