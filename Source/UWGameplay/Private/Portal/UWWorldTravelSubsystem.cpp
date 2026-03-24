// Copyright NALWorlds Team. All Rights Reserved.

#include "Portal/UWWorldTravelSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "UWGameplay.h"

void UUWWorldTravelSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UE_LOG(LogUWGameplay, Log, TEXT("UWWorldTravelSubsystem initialized."));
}

void UUWWorldTravelSubsystem::Deinitialize()
{
	// Clean up on full shutdown — clear the shared static store and local tracking
	FUWTransferPayloadStore::Clear();
	ActiveTravels.Empty();

	UE_LOG(LogUWGameplay, Log, TEXT("UWWorldTravelSubsystem deinitialized."));

	Super::Deinitialize();
}

// ========== Travel API ==========

bool UUWWorldTravelSubsystem::InitiateTravel(APlayerController* Player, const FUWWorldReference& Destination, const FUWWorldTransferPayload& Payload)
{
	if (!Player)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWWorldTravelSubsystem::InitiateTravel — null player."));
		return false;
	}

	if (!Destination.IsValid())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWWorldTravelSubsystem::InitiateTravel — invalid destination."));
		OnTravelFailed.Broadcast(Player, TEXT("Invalid destination"));
		return false;
	}

	// Check for duplicate travel
	if (ActiveTravels.Contains(Player))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWWorldTravelSubsystem::InitiateTravel — player %s already traveling."),
			*Player->GetName());
		OnTravelFailed.Broadcast(Player, TEXT("Already traveling"));
		return false;
	}

	// Store payload and track travel
	StorePendingPayload(Payload);
	ActiveTravels.Add(Player, Destination);

	OnTravelInitiated.Broadcast(Player, Destination);

	UE_LOG(LogUWGameplay, Log, TEXT("UWWorldTravelSubsystem: Travel initiated for %s to world '%s' (%s)."),
		*Player->GetName(),
		*Destination.WorldName.ToString(),
		Destination.bIsLocalMap ? TEXT("local") : TEXT("remote"));

	// Execute the travel
	UWorld* World = Player->GetWorld();
	if (!World)
	{
		ActiveTravels.Remove(Player);
		OnTravelFailed.Broadcast(Player, TEXT("No world context"));
		RecordTravel(Payload.GetPlayerIDString(), Payload.DisplayName,
			Payload.SourceWorldID, Payload.DestinationWorldID, false);
		return false;
	}

	if (Destination.bIsLocalMap)
	{
		const FString MapURL = Destination.MapPath.GetAssetPathString();
		if (MapURL.IsEmpty())
		{
			ActiveTravels.Remove(Player);
			OnTravelFailed.Broadcast(Player, TEXT("Empty map path"));
			RecordTravel(Payload.GetPlayerIDString(), Payload.DisplayName,
				Payload.SourceWorldID, Payload.DestinationWorldID, false);
			return false;
		}

		// Server travel brings all clients
		if (AGameModeBase* GM = World->GetAuthGameMode())
		{
			GM->bUseSeamlessTravel = true;
			World->ServerTravel(MapURL, true);
		}
		else
		{
			Player->ClientTravel(MapURL, TRAVEL_Relative, true);
		}
	}
	else
	{
		if (Destination.ServerAddress.IsEmpty())
		{
			ActiveTravels.Remove(Player);
			OnTravelFailed.Broadcast(Player, TEXT("Empty server address"));
			RecordTravel(Payload.GetPlayerIDString(), Payload.DisplayName,
				Payload.SourceWorldID, Payload.DestinationWorldID, false);
			return false;
		}

		Player->ClientTravel(Destination.ServerAddress, TRAVEL_Absolute, false);
	}

	RecordTravel(Payload.GetPlayerIDString(), Payload.DisplayName,
		Payload.SourceWorldID, Payload.DestinationWorldID, true);

	return true;
}

void UUWWorldTravelSubsystem::CancelTravel(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	const FString PlayerKey = GetPlayerIDKeyFromController(Player);

	if (ActiveTravels.Remove(Player) > 0)
	{
		UE_LOG(LogUWGameplay, Log, TEXT("UWWorldTravelSubsystem: Travel cancelled for %s."), *Player->GetName());
	}

	// Remove pending payload if travel hasn't started yet
	if (!PlayerKey.IsEmpty())
	{
		FUWTransferPayloadStore::Remove(PlayerKey);
	}
}

bool UUWWorldTravelSubsystem::IsPlayerTraveling(APlayerController* Player) const
{
	return Player && ActiveTravels.Contains(Player);
}

// ========== Payload Management ==========

void UUWWorldTravelSubsystem::StorePendingPayload(const FUWWorldTransferPayload& Payload)
{
	const FString Key = Payload.GetPlayerIDString();
	if (Key.IsEmpty())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWWorldTravelSubsystem::StorePendingPayload — cannot store payload with empty player ID."));
		return;
	}

	FUWTransferPayloadStore::Store(Key, Payload);

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWWorldTravelSubsystem: Stored pending payload for player '%s' (inventory: %d bytes, quests: %d bytes, avatar: %d bytes)."),
		*Key, Payload.InventoryData.Num(), Payload.QuestProgress.Num(), Payload.AvatarData.Num());
}

const FUWWorldTransferPayload* UUWWorldTravelSubsystem::RetrievePendingPayload(const FUniqueNetIdRepl& PlayerID) const
{
	const FString Key = GetPlayerIDKey(PlayerID);
	return FUWTransferPayloadStore::Retrieve(Key);
}

bool UUWWorldTravelSubsystem::GetPendingPayload(APlayerController* Player, FUWWorldTransferPayload& OutPayload) const
{
	if (!Player)
	{
		return false;
	}

	const FString Key = GetPlayerIDKeyFromController(Player);
	const FUWWorldTransferPayload* Found = FUWTransferPayloadStore::Retrieve(Key);
	if (Found)
	{
		OutPayload = *Found;
		return true;
	}

	return false;
}

void UUWWorldTravelSubsystem::ClearPendingPayload(const FUniqueNetIdRepl& PlayerID)
{
	const FString Key = GetPlayerIDKey(PlayerID);
	if (FUWTransferPayloadStore::Remove(Key))
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWWorldTravelSubsystem: Cleared pending payload for '%s'."), *Key);
	}
}

bool UUWWorldTravelSubsystem::HasPendingPayload(const FUniqueNetIdRepl& PlayerID) const
{
	const FString Key = GetPlayerIDKey(PlayerID);
	return FUWTransferPayloadStore::Contains(Key);
}

// ========== Arrival Handling ==========

void UUWWorldTravelSubsystem::HandlePlayerArrival(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	const FString Key = GetPlayerIDKeyFromController(Player);
	if (Key.IsEmpty())
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWWorldTravelSubsystem::HandlePlayerArrival — no player ID key for %s, skipping."),
			*Player->GetName());
		return;
	}

	const FUWWorldTransferPayload* Payload = FUWTransferPayloadStore::Retrieve(Key);
	if (!Payload)
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWWorldTravelSubsystem::HandlePlayerArrival — no pending payload for '%s'."), *Key);
		return;
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWWorldTravelSubsystem: Player '%s' arrived with transfer payload from world '%s'."),
		*Payload->DisplayName, *Payload->SourceWorldID);

	// Copy payload before clearing (Broadcast needs a valid reference)
	FUWWorldTransferPayload PayloadCopy = *Payload;

	// Apply the payload
	ApplyTransferPayload(Player, PayloadCopy);

	// Broadcast arrival
	OnPlayerArrived.Broadcast(Player, PayloadCopy);

	// Clear the consumed payload
	FUWTransferPayloadStore::Remove(Key);

	// Clean up active travel tracking (weak pointer may be stale from level transition)
	ActiveTravels.Remove(Player);

	// Fire completion event
	FUWWorldReference ArrivalWorld;
	ArrivalWorld.WorldID = PayloadCopy.DestinationWorldID;
	OnTravelCompleted.Broadcast(Player, ArrivalWorld);
}

void UUWWorldTravelSubsystem::ApplyTransferPayload(APlayerController* Player, const FUWWorldTransferPayload& Payload)
{
	if (!Player)
	{
		return;
	}

	APawn* Pawn = Player->GetPawn();
	if (!Pawn)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWWorldTravelSubsystem::ApplyTransferPayload — player %s has no pawn, deferring."),
			*Player->GetName());
		return;
	}

	const EUWTransferPolicy Policy = Payload.TransferPolicy;

	// Apply inventory
	if (Policy == EUWTransferPolicy::TransferAll || Policy == EUWTransferPolicy::TransferInventoryOnly)
	{
		if (Payload.InventoryData.Num() > 0)
		{
			ApplyInventoryData(Pawn, Payload.InventoryData);
		}

		// Apply currency balances
		if (Payload.CurrencyBalances.Num() > 0)
		{
			// Look for a currency/economy component on the pawn or player state
			TArray<UActorComponent*> Components;
			Pawn->GetComponents(Components);

			for (UActorComponent* Comp : Components)
			{
				if (Comp && Comp->ComponentHasTag(FName(TEXT("Economy"))))
				{
					// The economy component is expected to have properties matching currency names.
					// We set them via reflection for maximum flexibility.
					UClass* CompClass = Comp->GetClass();
					for (const auto& CurrencyPair : Payload.CurrencyBalances)
					{
						FProperty* Prop = CompClass->FindPropertyByName(CurrencyPair.Key);
						if (Prop)
						{
							if (FInt64Property* Int64Prop = CastField<FInt64Property>(Prop))
							{
								Int64Prop->SetPropertyValue_InContainer(Comp, CurrencyPair.Value);
							}
							else if (FIntProperty* IntProp = CastField<FIntProperty>(Prop))
							{
								IntProp->SetPropertyValue_InContainer(Comp, static_cast<int32>(CurrencyPair.Value));
							}
						}
					}

					UE_LOG(LogUWGameplay, Verbose, TEXT("Applied %d currency balances to %s."),
						Payload.CurrencyBalances.Num(), *Comp->GetName());
					break;
				}
			}
		}
	}

	// Apply quest/progression
	if (Policy == EUWTransferPolicy::TransferAll)
	{
		if (Payload.QuestProgress.Num() > 0)
		{
			ApplyQuestData(Pawn, Payload.QuestProgress);
		}

		// Apply avatar
		if (Payload.AvatarData.Num() > 0)
		{
			ApplyAvatarData(Pawn, Payload.AvatarData);
		}
	}

	// Apply custom data (game-specific extensions)
	if (Policy == EUWTransferPolicy::Custom || Policy == EUWTransferPolicy::TransferAll)
	{
		if (Payload.CustomData.Num() > 0)
		{
			// Custom data is stored as FName -> FString pairs. Game code can retrieve these
			// from the payload via the OnPlayerArrived event or by calling GetPendingPayload.
			UE_LOG(LogUWGameplay, Verbose, TEXT("Transfer payload contains %d custom data entries for %s."),
				Payload.CustomData.Num(), *Player->GetName());
		}
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWWorldTravelSubsystem: Applied transfer payload to %s (policy: %d)."),
		*Player->GetName(), static_cast<int32>(Policy));
}

void UUWWorldTravelSubsystem::ApplyInventoryData(APawn* Pawn, const TArray<uint8>& InventoryData)
{
	if (!Pawn || InventoryData.Num() == 0)
	{
		return;
	}

	FMemoryReader Reader(InventoryData, true);

	int32 ComponentCount = 0;
	Reader << ComponentCount;

	if (ComponentCount <= 0)
	{
		return;
	}

	UE_LOG(LogUWGameplay, Verbose, TEXT("Applying inventory data: %d serialized components."), ComponentCount);

	// Get existing inventory-tagged components on the pawn
	TMap<FString, UActorComponent*> ExistingComps;
	TArray<UActorComponent*> AllComponents;
	Pawn->GetComponents(AllComponents);
	for (UActorComponent* Comp : AllComponents)
	{
		if (Comp && Comp->ComponentHasTag(FName(TEXT("Inventory"))))
		{
			ExistingComps.Add(Comp->GetName(), Comp);
		}
	}

	for (int32 i = 0; i < ComponentCount; i++)
	{
		FString CompName;
		FString CompClass;
		Reader << CompName;
		Reader << CompClass;

		int32 CompDataSize = 0;
		Reader << CompDataSize;

		if (CompDataSize <= 0 || CompDataSize > InventoryData.Num())
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("Invalid component data size %d for '%s', skipping."), CompDataSize, *CompName);
			break;
		}

		TArray<uint8> CompData;
		CompData.SetNumUninitialized(CompDataSize);
		Reader.Serialize(CompData.GetData(), CompDataSize);

		// Find matching component on the pawn
		UActorComponent** ExistingComp = ExistingComps.Find(CompName);
		if (ExistingComp && *ExistingComp)
		{
			FMemoryReader CompReader(CompData, true);
			(*ExistingComp)->Serialize(CompReader);

			UE_LOG(LogUWGameplay, Verbose, TEXT("Deserialized inventory component '%s' (%d bytes)."),
				*CompName, CompDataSize);
		}
		else
		{
			UE_LOG(LogUWGameplay, Verbose, TEXT("No matching inventory component '%s' found on pawn, skipping."), *CompName);
		}
	}
}

void UUWWorldTravelSubsystem::ApplyQuestData(APawn* Pawn, const TArray<uint8>& QuestData)
{
	if (!Pawn || QuestData.Num() == 0)
	{
		return;
	}

	FMemoryReader Reader(QuestData, true);

	int32 ComponentCount = 0;
	Reader << ComponentCount;

	if (ComponentCount <= 0)
	{
		return;
	}

	UE_LOG(LogUWGameplay, Verbose, TEXT("Applying quest data: %d serialized components."), ComponentCount);

	TMap<FString, UActorComponent*> ExistingComps;
	TArray<UActorComponent*> AllComponents;
	Pawn->GetComponents(AllComponents);
	for (UActorComponent* Comp : AllComponents)
	{
		if (Comp && Comp->ComponentHasTag(FName(TEXT("Progression"))))
		{
			ExistingComps.Add(Comp->GetName(), Comp);
		}
	}

	for (int32 i = 0; i < ComponentCount; i++)
	{
		FString CompName;
		FString CompClass;
		Reader << CompName;
		Reader << CompClass;

		int32 CompDataSize = 0;
		Reader << CompDataSize;

		if (CompDataSize <= 0 || CompDataSize > QuestData.Num())
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("Invalid quest component data size %d for '%s', skipping."), CompDataSize, *CompName);
			break;
		}

		TArray<uint8> CompData;
		CompData.SetNumUninitialized(CompDataSize);
		Reader.Serialize(CompData.GetData(), CompDataSize);

		UActorComponent** ExistingComp = ExistingComps.Find(CompName);
		if (ExistingComp && *ExistingComp)
		{
			FMemoryReader CompReader(CompData, true);
			(*ExistingComp)->Serialize(CompReader);

			UE_LOG(LogUWGameplay, Verbose, TEXT("Deserialized quest component '%s' (%d bytes)."),
				*CompName, CompDataSize);
		}
		else
		{
			UE_LOG(LogUWGameplay, Verbose, TEXT("No matching quest component '%s' found on pawn, skipping."), *CompName);
		}
	}
}

void UUWWorldTravelSubsystem::ApplyAvatarData(APawn* Pawn, const TArray<uint8>& AvatarData)
{
	if (!Pawn || AvatarData.Num() == 0)
	{
		return;
	}

	FMemoryReader Reader(AvatarData, true);

	// Read pawn class (informational — we don't force-respawn with a different class)
	FString PawnClass;
	Reader << PawnClass;

	int32 ComponentCount = 0;
	Reader << ComponentCount;

	if (ComponentCount <= 0)
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("Avatar data contains pawn class '%s' but no components."), *PawnClass);
		return;
	}

	UE_LOG(LogUWGameplay, Verbose, TEXT("Applying avatar data: pawn class '%s', %d components."), *PawnClass, ComponentCount);

	TMap<FString, UActorComponent*> ExistingComps;
	TArray<UActorComponent*> AllComponents;
	Pawn->GetComponents(AllComponents);
	for (UActorComponent* Comp : AllComponents)
	{
		if (Comp && Comp->ComponentHasTag(FName(TEXT("Avatar"))))
		{
			ExistingComps.Add(Comp->GetName(), Comp);
		}
	}

	for (int32 i = 0; i < ComponentCount; i++)
	{
		FString CompName;
		FString CompClass;
		Reader << CompName;
		Reader << CompClass;

		int32 CompDataSize = 0;
		Reader << CompDataSize;

		if (CompDataSize <= 0 || CompDataSize > AvatarData.Num())
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("Invalid avatar component data size %d for '%s', skipping."), CompDataSize, *CompName);
			break;
		}

		TArray<uint8> CompData;
		CompData.SetNumUninitialized(CompDataSize);
		Reader.Serialize(CompData.GetData(), CompDataSize);

		UActorComponent** ExistingComp = ExistingComps.Find(CompName);
		if (ExistingComp && *ExistingComp)
		{
			FMemoryReader CompReader(CompData, true);
			(*ExistingComp)->Serialize(CompReader);

			UE_LOG(LogUWGameplay, Verbose, TEXT("Deserialized avatar component '%s' (%d bytes)."),
				*CompName, CompDataSize);
		}
		else
		{
			UE_LOG(LogUWGameplay, Verbose, TEXT("No matching avatar component '%s' found on pawn, skipping."), *CompName);
		}
	}
}

// ========== Travel History ==========

TArray<FUWTravelRecord> UUWWorldTravelSubsystem::GetTravelHistoryForPlayer(const FString& PlayerIDString) const
{
	TArray<FUWTravelRecord> Filtered;
	for (const FUWTravelRecord& Record : TravelHistory)
	{
		if (Record.PlayerIDString == PlayerIDString)
		{
			Filtered.Add(Record);
		}
	}
	return Filtered;
}

void UUWWorldTravelSubsystem::ClearTravelHistory()
{
	TravelHistory.Empty();
}

void UUWWorldTravelSubsystem::RecordTravel(const FString& PlayerIDString, const FString& DisplayName,
	const FString& FromWorldID, const FString& ToWorldID, bool bSuccess)
{
	FUWTravelRecord Record;
	Record.PlayerIDString = PlayerIDString;
	Record.DisplayName = DisplayName;
	Record.FromWorldID = FromWorldID;
	Record.ToWorldID = ToWorldID;
	Record.Timestamp = FDateTime::UtcNow();
	Record.bSuccess = bSuccess;

	TravelHistory.Add(Record);

	// Trim history to max size
	if (TravelHistory.Num() > MaxTravelHistorySize)
	{
		TravelHistory.RemoveAt(0, TravelHistory.Num() - MaxTravelHistorySize);
	}

	UE_LOG(LogUWGameplay, Verbose, TEXT("Travel recorded: %s (%s) from '%s' to '%s' — %s"),
		*DisplayName, *PlayerIDString, *FromWorldID, *ToWorldID,
		bSuccess ? TEXT("SUCCESS") : TEXT("FAILED"));
}

// ========== Helpers ==========

FString UUWWorldTravelSubsystem::GetPlayerIDKey(const FUniqueNetIdRepl& PlayerID)
{
	if (PlayerID.IsValid())
	{
		return PlayerID->ToString();
	}
	return FString();
}

FString UUWWorldTravelSubsystem::GetPlayerIDKeyFromController(const APlayerController* Player)
{
	if (!Player || !Player->PlayerState)
	{
		return FString();
	}

	FUniqueNetIdRepl NetID = Player->PlayerState->GetUniqueId();
	if (NetID.IsValid())
	{
		return NetID->ToString();
	}

	// Fallback: use player name
	return Player->PlayerState->GetPlayerName();
}
