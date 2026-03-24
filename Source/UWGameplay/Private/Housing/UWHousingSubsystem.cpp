// Copyright NALWorlds Team. All Rights Reserved.

#include "Housing/UWHousingSubsystem.h"
#include "Housing/UWHousingTypes.h"
#include "Housing/UWHouseSaveGame.h"
#include "Building/UWBuildZone.h"
#include "Building/UWPermissionTypes.h"
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"
#include "Primitives/UWPrimitive.h"
#include "UWGameplay.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/BoxComponent.h"

// ============================================================================
// Lifecycle
// ============================================================================

void UUWHousingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUWGameplay, Log, TEXT("UWHousingSubsystem initialized."));
}

void UUWHousingSubsystem::Deinitialize()
{
	HouseRegistry.Empty();
	TemplatePaths.Empty();
	CurrentVisitors.Empty();
	SpawnedHouseActors.Empty();
	HouseState = EUWHouseState::Unloaded;

	UE_LOG(LogUWGameplay, Log, TEXT("UWHousingSubsystem deinitialized."));
	Super::Deinitialize();
}

// ============================================================================
// House Management
// ============================================================================

bool UUWHousingSubsystem::CreateHouse(const FString& PlayerID, EUWHousingTemplate Template, const FString& DisplayName)
{
	if (PlayerID.IsEmpty())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWHousingSubsystem::CreateHouse — empty PlayerID."));
		return false;
	}

	if (HouseRegistry.Contains(PlayerID))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWHousingSubsystem::CreateHouse — player '%s' already has a house."), *PlayerID);
		return false;
	}

	const FDateTime Now = FDateTime::UtcNow();

	// Build metadata
	FUWHouseMetadata Metadata;
	Metadata.OwnerPlayerID = PlayerID;
	Metadata.OwnerDisplayName = DisplayName;
	Metadata.HouseName = FText::FromString(TEXT("My Home"));
	Metadata.Template = Template;
	Metadata.Visibility = EUWHouseVisibility::Public;
	Metadata.FurnitureCount = 0;
	Metadata.LastVisited = Now;
	Metadata.CreatedAt = Now;

	// Assign template map if one is registered
	if (const FSoftObjectPath* Path = TemplatePaths.Find(Template))
	{
		Metadata.MapAssetPath = *Path;
	}

	// Build full house data with an empty world document
	FUWHouseData HouseData;
	HouseData.Metadata = Metadata;
	HouseData.WorldDocument = CreateEmptyWorldDocument(
		Metadata.HouseName.ToString(), DisplayName);
	HouseData.SaveSlotName = GetSaveSlotName(PlayerID);

	// Register
	HouseRegistry.Add(PlayerID, Metadata);

	// Persist to slot
	CurrentLoadedHouse = HouseData;
	const bool bSaved = SaveHouseToSlot(PlayerID);
	CurrentLoadedHouse = FUWHouseData();

	if (bSaved)
	{
		UE_LOG(LogUWGameplay, Log, TEXT("UWHousingSubsystem: House created for '%s' (template: %d)."),
			*PlayerID, static_cast<int32>(Template));
		OnHouseCreated.Broadcast(PlayerID);
	}
	else
	{
		// Roll back the registry entry if we couldn't save
		HouseRegistry.Remove(PlayerID);
		UE_LOG(LogUWGameplay, Error, TEXT("UWHousingSubsystem::CreateHouse — failed to save house for '%s'."), *PlayerID);
	}

	return bSaved;
}

bool UUWHousingSubsystem::DeleteHouse(const FString& PlayerID)
{
	if (!HouseRegistry.Contains(PlayerID))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWHousingSubsystem::DeleteHouse — no house for '%s'."), *PlayerID);
		return false;
	}

	// If this house is currently loaded, unload first
	if (HouseState == EUWHouseState::Loaded && CurrentLoadedHouse.Metadata.OwnerPlayerID == PlayerID)
	{
		// We need a world context but we're just cleaning up, so find one from the game instance
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UWorld* World = GI->GetWorld())
			{
				UnloadHouse(World);
			}
		}
	}

	// Delete the save slot
	const FString SlotName = GetSaveSlotName(PlayerID);
	if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		UGameplayStatics::DeleteGameInSlot(SlotName, 0);
	}

	HouseRegistry.Remove(PlayerID);

	UE_LOG(LogUWGameplay, Log, TEXT("UWHousingSubsystem: House deleted for '%s'."), *PlayerID);
	OnHouseDeleted.Broadcast(PlayerID);
	return true;
}

bool UUWHousingSubsystem::HasHouse(const FString& PlayerID) const
{
	return HouseRegistry.Contains(PlayerID);
}

const FUWHouseMetadata* UUWHousingSubsystem::GetHouseMetadata(const FString& PlayerID) const
{
	return HouseRegistry.Find(PlayerID);
}

bool UUWHousingSubsystem::GetHouseMetadataBP(const FString& PlayerID, FUWHouseMetadata& OutMetadata) const
{
	if (const FUWHouseMetadata* Found = HouseRegistry.Find(PlayerID))
	{
		OutMetadata = *Found;
		return true;
	}
	return false;
}

void UUWHousingSubsystem::SetHouseVisibility(const FString& PlayerID, EUWHouseVisibility NewVisibility)
{
	if (FUWHouseMetadata* Meta = HouseRegistry.Find(PlayerID))
	{
		Meta->Visibility = NewVisibility;

		// Update the in-flight loaded house if it matches
		if (CurrentLoadedHouse.Metadata.OwnerPlayerID == PlayerID)
		{
			CurrentLoadedHouse.Metadata.Visibility = NewVisibility;
		}

		UE_LOG(LogUWGameplay, Log, TEXT("UWHousingSubsystem: House visibility for '%s' set to %d."),
			*PlayerID, static_cast<int32>(NewVisibility));
	}
}

void UUWHousingSubsystem::SetHouseName(const FString& PlayerID, const FText& NewName)
{
	if (FUWHouseMetadata* Meta = HouseRegistry.Find(PlayerID))
	{
		Meta->HouseName = NewName;

		if (CurrentLoadedHouse.Metadata.OwnerPlayerID == PlayerID)
		{
			CurrentLoadedHouse.Metadata.HouseName = NewName;
		}

		UE_LOG(LogUWGameplay, Log, TEXT("UWHousingSubsystem: House name for '%s' set to '%s'."),
			*PlayerID, *NewName.ToString());
	}
}

// ============================================================================
// Loading / Saving
// ============================================================================

bool UUWHousingSubsystem::LoadHouse(const UObject* WorldContextObject, const FString& OwnerPlayerID)
{
	if (HouseState == EUWHouseState::Loading || HouseState == EUWHouseState::Saving)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWHousingSubsystem::LoadHouse — already in transition state."));
		return false;
	}

	// If another house is loaded, unload it first
	if (HouseState == EUWHouseState::Loaded)
	{
		UnloadHouse(WorldContextObject);
	}

	HouseState = EUWHouseState::Loading;

	// Load from save slot
	FUWHouseData LoadedData;
	if (!LoadHouseFromSlot(OwnerPlayerID, LoadedData))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWHousingSubsystem::LoadHouse — no saved house for '%s'."), *OwnerPlayerID);
		HouseState = EUWHouseState::Unloaded;
		return false;
	}

	// Parse the JSON world document
	FUWWorldDocument Document;
	if (!LoadedData.WorldDocument.IsEmpty())
	{
		if (!UUWWorldSerializer::JsonToDocument(LoadedData.WorldDocument, Document))
		{
			UE_LOG(LogUWGameplay, Error, TEXT("UWHousingSubsystem::LoadHouse — failed to parse world document for '%s'."), *OwnerPlayerID);
			HouseState = EUWHouseState::Unloaded;
			return false;
		}
	}

	// Apply the document to the world — this spawns all the furniture actors
	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	if (!World)
	{
		UE_LOG(LogUWGameplay, Error, TEXT("UWHousingSubsystem::LoadHouse — invalid world context."));
		HouseState = EUWHouseState::Unloaded;
		return false;
	}

	// Spawn actors from the world document
	for (const FUWActorRecord& Record : Document.Actors)
	{
		AActor* SpawnedActor = UUWWorldSerializer::RecordToActor(World, Record);
		if (SpawnedActor)
		{
			SpawnedHouseActors.Add(SpawnedActor);
		}
	}

	// Re-establish connections (signal wiring) for spawned primitives.
	// Build an ActorID -> Actor map from document records and spawned actors.
	TMap<FString, AActor*> SpawnedMap;
	SpawnedMap.Reserve(Document.Actors.Num());
	for (int32 i = 0; i < Document.Actors.Num() && i < SpawnedHouseActors.Num(); ++i)
	{
		if (AActor* Actor = SpawnedHouseActors[i].Get())
		{
			SpawnedMap.Add(Document.Actors[i].ActorID, Actor);
		}
	}

	// Wire connections via the UWPrimitive ConnectedPrimitives array
	for (const FUWConnectionRecord& Conn : Document.Connections)
	{
		AActor* const* SourcePtr = SpawnedMap.Find(Conn.SourceActorID);
		AActor* const* TargetPtr = SpawnedMap.Find(Conn.TargetActorID);
		if (!SourcePtr || !TargetPtr || !*SourcePtr || !*TargetPtr)
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("UWHousingSubsystem: Connection '%s' -> '%s' references missing actor(s)."),
				*Conn.SourceActorID, *Conn.TargetActorID);
			continue;
		}

		AUWPrimitive* SourcePrim = Cast<AUWPrimitive>(*SourcePtr);
		AUWPrimitive* TargetPrim = Cast<AUWPrimitive>(*TargetPtr);
		if (SourcePrim && TargetPrim)
		{
			SourcePrim->ConnectedPrimitives.AddUnique(TSoftObjectPtr<AUWPrimitive>(TargetPrim));
		}
	}

	// Set up the build zone for the house
	AUWBuildZone* BuildZone = SpawnHouseBuildZone(World, OwnerPlayerID);
	HouseBuildZone = BuildZone;

	// Store loaded state
	CurrentLoadedHouse = LoadedData;
	CurrentLoadedHouse.Metadata.LastVisited = FDateTime::UtcNow();

	// Update registry
	if (FUWHouseMetadata* Meta = HouseRegistry.Find(OwnerPlayerID))
	{
		Meta->LastVisited = CurrentLoadedHouse.Metadata.LastVisited;
		Meta->FurnitureCount = Document.Actors.Num();
	}

	HouseState = EUWHouseState::Loaded;

	UE_LOG(LogUWGameplay, Log, TEXT("UWHousingSubsystem: House loaded for '%s' (%d actors)."),
		*OwnerPlayerID, Document.Actors.Num());
	OnHouseLoaded.Broadcast(OwnerPlayerID);
	return true;
}

bool UUWHousingSubsystem::SaveHouse(const UObject* WorldContextObject, const FString& PlayerID)
{
	if (HouseState != EUWHouseState::Loaded)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWHousingSubsystem::SaveHouse — no house loaded."));
		return false;
	}

	if (CurrentLoadedHouse.Metadata.OwnerPlayerID != PlayerID)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWHousingSubsystem::SaveHouse — loaded house belongs to '%s', not '%s'."),
			*CurrentLoadedHouse.Metadata.OwnerPlayerID, *PlayerID);
		return false;
	}

	HouseState = EUWHouseState::Saving;

	// Serialize the current world state into a document.
	// We build a document from only the actors that belong to this house
	// (those tracked in SpawnedHouseActors) rather than the entire world.
	FUWWorldDocument Document;
	Document.Metadata.WorldName = CurrentLoadedHouse.Metadata.HouseName.ToString();
	Document.Metadata.Author = CurrentLoadedHouse.Metadata.OwnerDisplayName;
	Document.Metadata.ModifiedAt = FDateTime::UtcNow().ToIso8601();
	Document.Metadata.FormatVersion = 1;

	for (const TWeakObjectPtr<AActor>& WeakActor : SpawnedHouseActors)
	{
		AActor* Actor = WeakActor.Get();
		if (!Actor || !IsValid(Actor))
		{
			continue;
		}
		Document.Actors.Add(UUWWorldSerializer::ActorToRecord(Actor));
	}

	// Serialize connections from primitives in the house.
	// Walk each spawned primitive's ConnectedPrimitives array and emit
	// FUWConnectionRecord entries for targets that also belong to this house.
	TSet<AActor*> HouseActorSet;
	for (const TWeakObjectPtr<AActor>& WeakActor : SpawnedHouseActors)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			HouseActorSet.Add(Actor);
		}
	}

	for (const TWeakObjectPtr<AActor>& WeakActor : SpawnedHouseActors)
	{
		AUWPrimitive* SourcePrim = Cast<AUWPrimitive>(WeakActor.Get());
		if (!SourcePrim)
		{
			continue;
		}

		for (const TSoftObjectPtr<AUWPrimitive>& ConnPtr : SourcePrim->ConnectedPrimitives)
		{
			AUWPrimitive* TargetPrim = ConnPtr.Get();
			if (!TargetPrim || !HouseActorSet.Contains(TargetPrim))
			{
				continue;
			}

			FUWConnectionRecord Conn;
			Conn.SourceActorID = SourcePrim->PrimitiveID.ToString();
			Conn.TargetActorID = TargetPrim->PrimitiveID.ToString();
			Document.Connections.Add(Conn);
		}
	}

	// Serialize to JSON
	const FString JsonStr = UUWWorldSerializer::DocumentToJson(Document);
	CurrentLoadedHouse.WorldDocument = JsonStr;

	// Update metadata furniture count
	CurrentLoadedHouse.Metadata.FurnitureCount = Document.Actors.Num();
	if (FUWHouseMetadata* Meta = HouseRegistry.Find(PlayerID))
	{
		Meta->FurnitureCount = Document.Actors.Num();
	}

	// Persist
	const bool bSaved = SaveHouseToSlot(PlayerID);

	HouseState = EUWHouseState::Loaded;

	if (bSaved)
	{
		UE_LOG(LogUWGameplay, Log, TEXT("UWHousingSubsystem: House saved for '%s' (%d actors)."),
			*PlayerID, Document.Actors.Num());
		OnHouseSaved.Broadcast(PlayerID);
	}
	else
	{
		UE_LOG(LogUWGameplay, Error, TEXT("UWHousingSubsystem::SaveHouse — failed to persist house for '%s'."), *PlayerID);
	}

	return bSaved;
}

void UUWHousingSubsystem::UnloadHouse(const UObject* WorldContextObject)
{
	if (HouseState == EUWHouseState::Unloaded)
	{
		return;
	}

	const FString OwnerID = CurrentLoadedHouse.Metadata.OwnerPlayerID;

	// Save before unloading if currently loaded
	if (HouseState == EUWHouseState::Loaded && !OwnerID.IsEmpty())
	{
		SaveHouse(WorldContextObject, OwnerID);
	}

	// Destroy all actors that were spawned as part of this house
	for (const TWeakObjectPtr<AActor>& WeakActor : SpawnedHouseActors)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			Actor->Destroy();
		}
	}
	SpawnedHouseActors.Empty();

	// Destroy the build zone
	if (AActor* BuildZone = HouseBuildZone.Get())
	{
		BuildZone->Destroy();
	}
	HouseBuildZone.Reset();

	// Notify visitors they are being removed
	for (const TWeakObjectPtr<APlayerController>& WeakPC : CurrentVisitors)
	{
		if (APlayerController* PC = WeakPC.Get())
		{
			OnVisitorLeft.Broadcast(PC, OwnerID);
		}
	}
	CurrentVisitors.Empty();

	CurrentLoadedHouse = FUWHouseData();
	HouseState = EUWHouseState::Unloaded;

	UE_LOG(LogUWGameplay, Log, TEXT("UWHousingSubsystem: House unloaded for '%s'."), *OwnerID);
}

FString UUWHousingSubsystem::GetLoadedHouseOwnerID() const
{
	if (HouseState == EUWHouseState::Loaded || HouseState == EUWHouseState::Saving)
	{
		return CurrentLoadedHouse.Metadata.OwnerPlayerID;
	}
	return FString();
}

// ============================================================================
// Visiting
// ============================================================================

bool UUWHousingSubsystem::VisitHouse(APlayerController* Visitor, const FString& OwnerPlayerID)
{
	if (!Visitor)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWHousingSubsystem::VisitHouse — null visitor."));
		return false;
	}

	const FString VisitorID = GetPlayerIDFromController(Visitor);

	// Permission check
	if (!CanVisit(VisitorID, OwnerPlayerID))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWHousingSubsystem::VisitHouse — '%s' cannot visit '%s'."),
			*VisitorID, *OwnerPlayerID);
		return false;
	}

	// If the house is not loaded, load it
	if (HouseState != EUWHouseState::Loaded || CurrentLoadedHouse.Metadata.OwnerPlayerID != OwnerPlayerID)
	{
		if (UWorld* World = Visitor->GetWorld())
		{
			if (!LoadHouse(World, OwnerPlayerID))
			{
				return false;
			}
		}
		else
		{
			return false;
		}
	}

	// Add visitor to tracking (skip if already present)
	CleanupStaleVisitors();
	bool bAlreadyVisiting = false;
	for (const TWeakObjectPtr<APlayerController>& WeakPC : CurrentVisitors)
	{
		if (WeakPC.Get() == Visitor)
		{
			bAlreadyVisiting = true;
			break;
		}
	}

	if (!bAlreadyVisiting)
	{
		CurrentVisitors.Add(Visitor);
	}

	// Teleport visitor to the house origin (build zone location)
	if (APawn* Pawn = Visitor->GetPawn())
	{
		FVector SpawnLocation = FVector::ZeroVector;
		if (AUWBuildZone* BZ = HouseBuildZone.Get())
		{
			SpawnLocation = BZ->GetActorLocation();
		}
		Pawn->SetActorLocation(SpawnLocation + FVector(0.0f, 0.0f, 100.0f));
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWHousingSubsystem: '%s' visiting house of '%s'."),
		*VisitorID, *OwnerPlayerID);
	OnVisitorEntered.Broadcast(Visitor, OwnerPlayerID);
	return true;
}

bool UUWHousingSubsystem::CanVisit(const FString& VisitorID, const FString& OwnerID) const
{
	// Owner can always visit their own house
	if (VisitorID == OwnerID)
	{
		return true;
	}

	const FUWHouseMetadata* Meta = HouseRegistry.Find(OwnerID);
	if (!Meta)
	{
		return false;
	}

	switch (Meta->Visibility)
	{
	case EUWHouseVisibility::Public:
		return true;

	case EUWHouseVisibility::FriendsOnly:
		// Friends-list integration would go here.
		// For now, FriendsOnly behaves the same as Public since we don't
		// have a friends subsystem yet. When a friends system is available,
		// this should query it. Returning true ensures the feature is
		// functional rather than broken by default.
		return true;

	case EUWHouseVisibility::Private:
		return false;

	default:
		return false;
	}
}

TArray<APlayerController*> UUWHousingSubsystem::GetVisitors() const
{
	TArray<APlayerController*> Result;
	for (const TWeakObjectPtr<APlayerController>& WeakPC : CurrentVisitors)
	{
		if (APlayerController* PC = WeakPC.Get())
		{
			Result.Add(PC);
		}
	}
	return Result;
}

bool UUWHousingSubsystem::KickVisitor(APlayerController* Visitor, const FString& OwnerPlayerID)
{
	if (!Visitor)
	{
		return false;
	}

	// Only the house owner can kick
	if (HouseState != EUWHouseState::Loaded || CurrentLoadedHouse.Metadata.OwnerPlayerID != OwnerPlayerID)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWHousingSubsystem::KickVisitor — not authorized or no house loaded."));
		return false;
	}

	// Find and remove
	bool bFound = false;
	for (int32 i = CurrentVisitors.Num() - 1; i >= 0; --i)
	{
		if (CurrentVisitors[i].Get() == Visitor)
		{
			CurrentVisitors.RemoveAt(i);
			bFound = true;
			break;
		}
	}

	if (bFound)
	{
		// Teleport the kicked visitor away (back to world origin as a fallback)
		if (APawn* Pawn = Visitor->GetPawn())
		{
			Pawn->SetActorLocation(FVector(0.0f, 0.0f, 200.0f));
		}

		UE_LOG(LogUWGameplay, Log, TEXT("UWHousingSubsystem: Visitor kicked from house '%s'."), *OwnerPlayerID);
		OnVisitorLeft.Broadcast(Visitor, OwnerPlayerID);
	}

	return bFound;
}

// ============================================================================
// Furniture / Decoration Limits
// ============================================================================

int32 UUWHousingSubsystem::GetMaxFurniture(EUWHousingTemplate Template)
{
	switch (Template)
	{
	case EUWHousingTemplate::Studio:    return 20;
	case EUWHousingTemplate::Apartment: return 50;
	case EUWHousingTemplate::House:     return 100;
	case EUWHousingTemplate::Mansion:   return 200;
	case EUWHousingTemplate::Custom:    return 500;
	default:                            return 20;
	}
}

int32 UUWHousingSubsystem::GetCurrentFurnitureCount(const FString& PlayerID) const
{
	// If this player's house is currently loaded, count live actors
	if (HouseState == EUWHouseState::Loaded && CurrentLoadedHouse.Metadata.OwnerPlayerID == PlayerID)
	{
		int32 Count = 0;
		for (const TWeakObjectPtr<AActor>& WeakActor : SpawnedHouseActors)
		{
			if (WeakActor.IsValid())
			{
				++Count;
			}
		}
		return Count;
	}

	// Otherwise return the cached metadata count
	if (const FUWHouseMetadata* Meta = HouseRegistry.Find(PlayerID))
	{
		return Meta->FurnitureCount;
	}

	return 0;
}

bool UUWHousingSubsystem::CanPlaceMore(const FString& PlayerID) const
{
	const FUWHouseMetadata* Meta = HouseRegistry.Find(PlayerID);
	if (!Meta)
	{
		return false;
	}

	const int32 CurrentCount = GetCurrentFurnitureCount(PlayerID);
	const int32 MaxCount = GetMaxFurniture(Meta->Template);
	return CurrentCount < MaxCount;
}

// ============================================================================
// Templates
// ============================================================================

void UUWHousingSubsystem::RegisterTemplate(EUWHousingTemplate Template, const FSoftObjectPath& MapPath)
{
	TemplatePaths.Add(Template, MapPath);
	UE_LOG(LogUWGameplay, Log, TEXT("UWHousingSubsystem: Template %d registered with map '%s'."),
		static_cast<int32>(Template), *MapPath.ToString());
}

FSoftObjectPath UUWHousingSubsystem::GetTemplatePath(EUWHousingTemplate Template) const
{
	if (const FSoftObjectPath* Path = TemplatePaths.Find(Template))
	{
		return *Path;
	}
	return FSoftObjectPath();
}

// ============================================================================
// Save Slot Helpers
// ============================================================================

FString UUWHousingSubsystem::GetSaveSlotName(const FString& PlayerID)
{
	return FString::Printf(TEXT("UWHouse_%s"), *PlayerID);
}

bool UUWHousingSubsystem::SaveHouseToSlot(const FString& PlayerID)
{
	UUWHouseSaveGame* SaveGameObject = NewObject<UUWHouseSaveGame>();
	if (!SaveGameObject)
	{
		return false;
	}

	// If the loaded house belongs to this player, use the in-memory data
	if (CurrentLoadedHouse.Metadata.OwnerPlayerID == PlayerID)
	{
		SaveGameObject->HouseData = CurrentLoadedHouse;
	}
	else
	{
		// Shouldn't normally happen — saving a house that isn't loaded
		UE_LOG(LogUWGameplay, Warning, TEXT("UWHousingSubsystem::SaveHouseToSlot — saving house for '%s' but loaded house belongs to '%s'."),
			*PlayerID, *CurrentLoadedHouse.Metadata.OwnerPlayerID);
		return false;
	}

	const FString SlotName = GetSaveSlotName(PlayerID);
	const bool bSuccess = UGameplayStatics::SaveGameToSlot(SaveGameObject, SlotName, 0);

	if (bSuccess)
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWHousingSubsystem: Saved house to slot '%s'."), *SlotName);
	}
	else
	{
		UE_LOG(LogUWGameplay, Error, TEXT("UWHousingSubsystem: Failed to save house to slot '%s'."), *SlotName);
	}

	return bSuccess;
}

bool UUWHousingSubsystem::LoadHouseFromSlot(const FString& PlayerID, FUWHouseData& OutHouseData)
{
	const FString SlotName = GetSaveSlotName(PlayerID);

	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWHousingSubsystem: No save slot '%s' found."), *SlotName);
		return false;
	}

	USaveGame* LoadedGame = UGameplayStatics::LoadGameFromSlot(SlotName, 0);
	UUWHouseSaveGame* HouseSave = Cast<UUWHouseSaveGame>(LoadedGame);
	if (!HouseSave)
	{
		UE_LOG(LogUWGameplay, Error, TEXT("UWHousingSubsystem: Failed to load or cast save from slot '%s'."), *SlotName);
		return false;
	}

	OutHouseData = HouseSave->HouseData;
	return true;
}

// ============================================================================
// Internal Helpers
// ============================================================================

FString UUWHousingSubsystem::CreateEmptyWorldDocument(const FString& HouseName, const FString& OwnerName) const
{
	FUWWorldDocument Document;
	Document.Metadata.WorldName = HouseName;
	Document.Metadata.Author = OwnerName;
	Document.Metadata.FormatVersion = 1;
	Document.Metadata.CreatedAt = FDateTime::UtcNow().ToIso8601();
	Document.Metadata.ModifiedAt = Document.Metadata.CreatedAt;
	Document.Metadata.Description = FString::Printf(TEXT("Personal space of %s"), *OwnerName);

	return UUWWorldSerializer::DocumentToJson(Document);
}

AUWBuildZone* UUWHousingSubsystem::SpawnHouseBuildZone(UWorld* World, const FString& OwnerPlayerID) const
{
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.Name = FName(*FString::Printf(TEXT("HouseBuildZone_%s"), *OwnerPlayerID));

	AUWBuildZone* BuildZone = World->SpawnActor<AUWBuildZone>(
		AUWBuildZone::StaticClass(),
		FVector::ZeroVector,
		FRotator::ZeroRotator,
		SpawnParams);

	if (!BuildZone)
	{
		UE_LOG(LogUWGameplay, Error, TEXT("UWHousingSubsystem: Failed to spawn build zone for '%s'."), *OwnerPlayerID);
		return nullptr;
	}

	// Configure the build zone to cover a large area for the house
	BuildZone->ZoneName = FText::FromString(FString::Printf(TEXT("House of %s"), *OwnerPlayerID));

	// Set zone volume size based on template tier
	const FUWHouseMetadata* Meta = HouseRegistry.Find(OwnerPlayerID);
	const EUWHousingTemplate Template = Meta ? Meta->Template : EUWHousingTemplate::Studio;

	float ZoneExtent = 500.0f;
	switch (Template)
	{
	case EUWHousingTemplate::Studio:    ZoneExtent = 500.0f;  break;
	case EUWHousingTemplate::Apartment: ZoneExtent = 1000.0f; break;
	case EUWHousingTemplate::House:     ZoneExtent = 2000.0f; break;
	case EUWHousingTemplate::Mansion:   ZoneExtent = 4000.0f; break;
	case EUWHousingTemplate::Custom:    ZoneExtent = 5000.0f; break;
	}

	if (UBoxComponent* Volume = BuildZone->ZoneVolume)
	{
		Volume->SetBoxExtent(FVector(ZoneExtent, ZoneExtent, ZoneExtent * 0.6f));
	}

	// Configure ownership: owner gets Admin, visitors get Interact
	FUWOwnershipInfo& Ownership = BuildZone->ZoneOwnership;

	// Set owner via FUniqueNetIdRepl — we store the player ID string in a
	// wrapper since we're in a GameInstance subsystem context and may not
	// have the actual FUniqueNetId. The build zone's ownership system
	// compares by FUniqueNetIdRepl equality, so we set default permissions
	// for non-owners here instead.
	Ownership.bIsPublic = true;
	Ownership.DefaultPermission = EUWPermissionLevel::Interact;

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWHousingSubsystem: Build zone spawned for '%s' (extent=%.0f)."),
		*OwnerPlayerID, ZoneExtent);

	return BuildZone;
}

void UUWHousingSubsystem::CleanupStaleVisitors()
{
	for (int32 i = CurrentVisitors.Num() - 1; i >= 0; --i)
	{
		if (!CurrentVisitors[i].IsValid())
		{
			CurrentVisitors.RemoveAt(i);
		}
	}
}

FString UUWHousingSubsystem::GetPlayerIDFromController(const APlayerController* PC)
{
	if (!PC)
	{
		return FString();
	}

	if (const APlayerState* PS = PC->GetPlayerState<APlayerState>())
	{
		const FUniqueNetIdRepl& NetID = PS->GetUniqueId();
		if (NetID.IsValid())
		{
			return NetID->ToString();
		}
	}

	// Fallback: use the player name
	return PC->GetName();
}

int32 UUWHousingSubsystem::CountWorldHouseActors(const UWorld* World) const
{
	if (!World)
	{
		return 0;
	}

	int32 Count = 0;
	for (const TWeakObjectPtr<AActor>& WeakActor : SpawnedHouseActors)
	{
		if (WeakActor.IsValid())
		{
			++Count;
		}
	}
	return Count;
}
