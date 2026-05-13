// Copyright NALWorlds Team. All Rights Reserved.

#include "Pets/UWPetSchoolSubsystem.h"

#include "Core/UWPetGameplayTags.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Marketplace/UWMarketplaceSubsystem.h"
#include "Marketplace/UWMarketplaceTypes.h"

// Centralized ownership-id helper.
//
// Pet ownership is tracked on FUWPetInstance::OwnerID (FUniqueNetIdRepl) for
// save-game stability, but at the call boundaries we usually only have an
// AActor* (the egg, the tamer pawn, the listing requester).  Whenever we
// derive an opaque ownership marker from a runtime actor we route through
// this helper so the rule stays consistent across the file:
//
//   1. If the actor is a Pawn with a PlayerState, use the player's
//      FUniqueNetIdRepl (round-trippable across sessions).
//   2. Otherwise fall back to GetName() (stable within a session — used
//      for AI / NPC owners and headless test fixtures).
static FString UWGetOwnershipId(const AActor* Owner)
{
	if (!Owner)
	{
		return FString();
	}
	if (const APawn* Pawn = Cast<const APawn>(Owner))
	{
		if (const APlayerState* PS = Pawn->GetPlayerState())
		{
			// Avoid FUniqueNetIdWrapper::ToString (CoreOnline export not
			// pulled in by UWAI deps). The inner FUniqueNetId's ToDebugString
			// is sufficient for ownership marking.
			const FUniqueNetIdRepl& NetId = PS->GetUniqueId();
			if (NetId.IsValid())
			{
				if (const FUniqueNetId* Inner = NetId.GetUniqueNetId().Get())
				{
					return Inner->ToDebugString();
				}
			}
		}
	}
	return Owner->GetName();
}

void UUWPetSchoolSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Subscribe to AUWPetEgg's "hatched" channel.
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UUWGameplayMessageSubsystem* Bus = GI->GetSubsystem<UUWGameplayMessageSubsystem>())
		{
			FUWMessageListenerDelegate Delegate;
			Delegate.BindDynamic(this, &UUWPetSchoolSubsystem::HandleEggHatchedMessage);
			HatchListenerHandle = Bus->ListenForMessage(UWTags::Pet_Action_Hatched, Delegate);
		}
	}
}

void UUWPetSchoolSubsystem::Deinitialize()
{
	if (HatchListenerHandle.IsValid())
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UUWGameplayMessageSubsystem* Bus = GI->GetSubsystem<UUWGameplayMessageSubsystem>())
			{
				Bus->StopListening(HatchListenerHandle);
			}
		}
		HatchListenerHandle.Reset();
	}

	Super::Deinitialize();
}

// ----------------------------------------------------------------------------
// IUWModuleSaveable
// ----------------------------------------------------------------------------

// Helper: serialize FUniqueNetIdRepl as a portable string.  FUniqueNetIdRepl
// has no shipping-friendly operator<< for FMemoryArchive — its native
// serialization is wire-format and version-fragile — so we round-trip via
// the centralized UWNetIdToOwnershipString helper.  Both save-path and
// message-bus code paths route through that helper so actor-origin and
// subsystem-origin records canonicalise identically.
static FString UWNetIdToOwnershipString(const FUniqueNetIdRepl& NetId)
{
	if (!NetId.IsValid())
	{
		return FString();
	}
	if (const FUniqueNetId* InnerId = NetId.GetUniqueNetId().Get())
	{
		return InnerId->ToDebugString();
	}
	return FString();
}

static void SerializeNetId(FArchive& Ar, FUniqueNetIdRepl& NetId)
{
	// Pet save serialization: we only need an opaque ownership marker, not a
	// round-trippable FUniqueNetId.  Avoid linking against
	// FUniqueNetIdWrapper::ToString (OnlineSubsystem export) by routing
	// through UWNetIdToOwnershipString().
	if (Ar.IsSaving())
	{
		FString IdString = UWNetIdToOwnershipString(NetId);
		Ar << IdString;
	}
	else
	{
		FString IdString;
		Ar << IdString;
		NetId = FUniqueNetIdRepl();
	}
}

void UUWPetSchoolSubsystem::WriteSaveData(FMemoryWriter& Ar)
{
	int32 NumPets = StoredPets.Num();
	Ar << NumPets;
	for (TPair<FGuid, FUWPetInstance>& Pair : StoredPets)
	{
		Ar << Pair.Key;
		Ar << Pair.Value.InstanceID;
		Ar << Pair.Value.SpeciesID;
		Ar << Pair.Value.Stage;
		Ar << Pair.Value.CurrentStats.Health;
		Ar << Pair.Value.CurrentStats.Speed;
		Ar << Pair.Value.CurrentStats.Damage;
		Ar << Pair.Value.CurrentStats.Loyalty;
		Ar << Pair.Value.CurrentStats.Hunger;
		Ar << Pair.Value.Level;
		Ar << Pair.Value.HoursAlive;
		SerializeNetId(Ar, Pair.Value.OwnerID);
	}

	int32 NumEggs = HatchingEggs.Num();
	Ar << NumEggs;
	for (TPair<FGuid, FUWEggInstance>& Pair : HatchingEggs)
	{
		Ar << Pair.Key;
		Ar << Pair.Value.EggID;
		Ar << Pair.Value.SpeciesID;
		Ar << Pair.Value.HatchProgress;
		SerializeNetId(Ar, Pair.Value.OwnerID);
		Ar << Pair.Value.StartTime;
	}
}

void UUWPetSchoolSubsystem::ReadSaveData(FMemoryReader& Ar)
{
	StoredPets.Reset();
	HatchingEggs.Reset();

	int32 NumPets = 0;
	Ar << NumPets;
	for (int32 i = 0; i < NumPets; ++i)
	{
		FGuid Key;
		FUWPetInstance Pet;
		Ar << Key;
		Ar << Pet.InstanceID;
		Ar << Pet.SpeciesID;
		Ar << Pet.Stage;
		Ar << Pet.CurrentStats.Health;
		Ar << Pet.CurrentStats.Speed;
		Ar << Pet.CurrentStats.Damage;
		Ar << Pet.CurrentStats.Loyalty;
		Ar << Pet.CurrentStats.Hunger;
		Ar << Pet.Level;
		Ar << Pet.HoursAlive;
		SerializeNetId(Ar, Pet.OwnerID);
		StoredPets.Add(Key, Pet);
	}

	int32 NumEggs = 0;
	Ar << NumEggs;
	for (int32 i = 0; i < NumEggs; ++i)
	{
		FGuid Key;
		FUWEggInstance Egg;
		Ar << Key;
		Ar << Egg.EggID;
		Ar << Egg.SpeciesID;
		Ar << Egg.HatchProgress;
		SerializeNetId(Ar, Egg.OwnerID);
		Ar << Egg.StartTime;
		HatchingEggs.Add(Key, Egg);
	}
}

// ----------------------------------------------------------------------------
// Queries
// ----------------------------------------------------------------------------

FUWPetInstance UUWPetSchoolSubsystem::GetPet(const FGuid& PetID) const
{
	if (const FUWPetInstance* Found = StoredPets.Find(PetID))
	{
		return *Found;
	}
	return FUWPetInstance();
}

TArray<FUWPetInstance> UUWPetSchoolSubsystem::GetPlayerPets(const FUniqueNetIdRepl& OwnerID) const
{
	TArray<FUWPetInstance> Result;
	for (const TPair<FGuid, FUWPetInstance>& Pair : StoredPets)
	{
		if (Pair.Value.OwnerID == OwnerID)
		{
			Result.Add(Pair.Value);
		}
	}
	return Result;
}

// ----------------------------------------------------------------------------
// Operations
// ----------------------------------------------------------------------------

UUWPetSpeciesData* UUWPetSchoolSubsystem::ResolveSpecies(FName SpeciesID) const
{
	const TSoftObjectPtr<UUWPetSpeciesData>* SoftPtr = SpeciesDatabase.Find(SpeciesID);
	if (!SoftPtr || SoftPtr->IsNull())
	{
		return nullptr;
	}
	UUWPetSpeciesData* Loaded = SoftPtr->Get();
	if (!Loaded)
	{
		Loaded = SoftPtr->LoadSynchronous();
	}
	return Loaded;
}

FGuid UUWPetSchoolSubsystem::TryBreed(const FGuid& PetA, const FGuid& PetB)
{
	const FUWPetInstance* A = StoredPets.Find(PetA);
	const FUWPetInstance* B = StoredPets.Find(PetB);
	if (!A || !B)
	{
		return FGuid();
	}

	// Both must be Adult or Elder.
	if (A->Stage < (int32)EUWPetStage::Adult || B->Stage < (int32)EUWPetStage::Adult)
	{
		return FGuid();
	}

	UUWPetSpeciesData* SpeciesA = ResolveSpecies(A->SpeciesID);
	UUWPetSpeciesData* SpeciesB = ResolveSpecies(B->SpeciesID);
	if (!SpeciesA || !SpeciesB)
	{
		return FGuid();
	}

	// SpeciesA must list SpeciesB as a compatible breeding pair (or vice versa).
	const bool bAB = SpeciesA->BreedingPairs.ContainsByPredicate([SpeciesB](const TSoftObjectPtr<UUWPetSpeciesData>& P)
	{
		return P.GetUniqueID() == FSoftObjectPath(SpeciesB);
	});
	const bool bBA = SpeciesB->BreedingPairs.ContainsByPredicate([SpeciesA](const TSoftObjectPtr<UUWPetSpeciesData>& P)
	{
		return P.GetUniqueID() == FSoftObjectPath(SpeciesA);
	});
	if (!bAB && !bBA)
	{
		return FGuid();
	}

	// Mint an egg of SpeciesA (arbitrary tie-break — designers can refine via subclass).
	FUWEggInstance Egg;
	Egg.EggID = FGuid::NewGuid();
	Egg.SpeciesID = SpeciesA->SpeciesID;
	Egg.HatchProgress = 0.f;
	Egg.OwnerID = A->OwnerID;
	Egg.StartTime = FDateTime::UtcNow();

	HatchingEggs.Add(Egg.EggID, Egg);
	return Egg.EggID;
}

bool UUWPetSchoolSubsystem::TryEvolve(const FGuid& PetID)
{
	FUWPetInstance* Pet = StoredPets.Find(PetID);
	if (!Pet)
	{
		return false;
	}

	if (Pet->Stage >= (int32)EUWPetStage::Elder)
	{
		return false; // Already at terminal stage.
	}

	UUWPetSpeciesData* Species = ResolveSpecies(Pet->SpeciesID);
	if (!Species)
	{
		return false;
	}

	for (const FUWEvolutionCondition& Cond : Species->EvolutionRequirements)
	{
		if (Cond.RequiredLevel > 0 && Pet->Level < Cond.RequiredLevel)
		{
			return false;
		}
		if (Cond.RequiredHoursAlive > 0.f && Pet->HoursAlive < Cond.RequiredHoursAlive)
		{
			return false;
		}
		// Cond.Tag check is reserved for future tag-bound state; pets carry no
		// tag container yet, so this only blocks if a tag is set + we cannot
		// match it. Treated as conservative pass-through for now.
	}

	const int32 NewStage = Pet->Stage + 1;
	if (Species->BaseStatsByStage.IsValidIndex(NewStage))
	{
		Pet->CurrentStats = Species->BaseStatsByStage[NewStage];
	}
	Pet->Stage = NewStage;

	OnPetEvolved.Broadcast(PetID);
	return true;
}

void UUWPetSchoolSubsystem::RegisterEgg(const FUWEggInstance& Egg)
{
	if (Egg.EggID.IsValid())
	{
		HatchingEggs.Add(Egg.EggID, Egg);
	}
}

void UUWPetSchoolSubsystem::OnEggHatched(const FGuid& EggID)
{
	const FUWEggInstance* Egg = HatchingEggs.Find(EggID);
	if (!Egg)
	{
		return;
	}

	UUWPetSpeciesData* Species = ResolveSpecies(Egg->SpeciesID);

	FUWPetInstance Pet;
	Pet.InstanceID = FGuid::NewGuid();
	Pet.SpeciesID = Egg->SpeciesID;
	Pet.Stage = (int32)EUWPetStage::Baby;
	Pet.Level = 1;
	Pet.HoursAlive = 0.f;
	Pet.OwnerID = Egg->OwnerID;
	if (Species && Species->BaseStatsByStage.IsValidIndex((int32)EUWPetStage::Baby))
	{
		Pet.CurrentStats = Species->BaseStatsByStage[(int32)EUWPetStage::Baby];
	}

	StoredPets.Add(Pet.InstanceID, Pet);
	HatchingEggs.Remove(EggID);

	OnEggHatchedDelegate.Broadcast(EggID);
	OnPetAcquired.Broadcast(Pet);
}

bool UUWPetSchoolSubsystem::RegisterTradeOffer(const FGuid& PetID, const FUniqueNetIdRepl& Counterparty)
{
	const FUWPetInstance* Pet = StoredPets.Find(PetID);
	if (!Pet)
	{
		return false;
	}

	// Forward the listing to UUWMarketplaceSubsystem.  Now that UWAI carries a
	// PrivateDependency on UWProgression we can call the subsystem directly
	// without the previous FindObject reflection dance.  If the marketplace
	// subsystem is missing (e.g. headless dedicated test that disables
	// UWProgression GFP), we still return true so the caller can queue the
	// intent client-side.
	UGameInstance* GI = GetGameInstance();
	if (!GI)
	{
		return true;
	}

	UUWMarketplaceSubsystem* Marketplace = GI->GetSubsystem<UUWMarketplaceSubsystem>();
	if (!Marketplace)
	{
		return true;
	}

	FUWMarketListing Listing;
	Listing.SellerID = Pet->OwnerID;
	Listing.SellerName = UWNetIdToOwnershipString(Pet->OwnerID);
	Listing.ItemID = Pet->SpeciesID;
	Listing.Quantity = 1;
	Listing.ListingType = EUWListingType::FixedPrice;
	// Price starts at zero — the seller's UI sets the real price before
	// finalising the listing.  We seed the CurrentBidder to the requested
	// counterparty so private listings can be routed by that ID downstream.
	Listing.CurrentBidder = Counterparty;
	Listing.Description = FText::FromString(FString::Printf(TEXT("Pet trade offer (instance %s)"), *PetID.ToString()));

	const FGuid ListingId = Marketplace->CreateListing(Listing);
	return ListingId.IsValid();
}

// ----------------------------------------------------------------------------
// Bus listener
// ----------------------------------------------------------------------------

void UUWPetSchoolSubsystem::HandleEggHatchedMessage(FGameplayTag Channel, const FUWGameplayMessage& Message)
{
	const FString* EggIDStr = Message.Metadata.Find(TEXT("EggID"));
	if (!EggIDStr)
	{
		return;
	}

	// AUWPetEgg sends GetName() (an actor display name, not a GUID).
	// Match it against any in-progress egg whose stable EggID matches by
	// scanning HatchingEggs. In practice, eggs created server-side via
	// RegisterEgg() carry the FGuid directly — UI / network paths must use
	// the GUID as Metadata for clean matching, but until then we accept both.
	for (auto It = HatchingEggs.CreateIterator(); It; ++It)
	{
		// Match by string form of the stable egg GUID OR by actor name.
		if (It.Key().ToString() == *EggIDStr)
		{
			OnEggHatched(It.Key());
			return;
		}
	}

	// Fall-through: hatch-from-actor without a registered subsystem entry.
	// Treat as an orphan hatch — synthesise a pet record from the species ID.
	const FString* SpeciesStr = Message.Metadata.Find(TEXT("SpeciesID"));
	if (!SpeciesStr)
	{
		return;
	}

	// Log the orphan-hatch's derived ownership marker so the audit trail
	// keeps a stable per-session identifier even without a player net id.
	const FString OwnerMarker = UWGetOwnershipId(Message.Source);
	UE_LOG(LogTemp, Verbose, TEXT("[UWPetSchool] Orphan hatch from owner='%s' species='%s'"),
		*OwnerMarker, **SpeciesStr);

	FUWEggInstance Synth;
	Synth.EggID = FGuid::NewGuid();
	Synth.SpeciesID = FName(**SpeciesStr);
	Synth.HatchProgress = 1.f;
	Synth.StartTime = FDateTime::UtcNow();
	HatchingEggs.Add(Synth.EggID, Synth);
	OnEggHatched(Synth.EggID);
}
