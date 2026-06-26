// Copyright NALWorlds Team. All Rights Reserved.

#include "QuestGen/UWQuestGenLiveResolver.h"

#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameplayTagContainer.h"
#include "GameplayTagAssetInterface.h"
#include "UObject/Class.h"
#include "UObject/UnrealType.h"

namespace UWQuestGenLiveResolverPrivate
{
	/** UClass cache for cross-module reflection lookups. Each accessor is one-shot
	 *  and stays nullptr for the lifetime of the editor session if the owning
	 *  module is not loaded — the resolver then silently returns false for the
	 *  affected symbols, which is exactly what we want. */

	UClass* FindClassOnce(const TCHAR* PathName)
	{
		return FindObject<UClass>(nullptr, PathName);
	}

	UClass* GetConditionComponentClass()
	{
		static UClass* CachedClass = nullptr;
		static bool bLookedUp = false;
		if (!bLookedUp)
		{
			CachedClass = FindClassOnce(TEXT("/Script/UWBio.UWConditionComponent"));
			bLookedUp = true;
		}
		return CachedClass;
	}

	UClass* GetFactionComponentClass()
	{
		static UClass* CachedClass = nullptr;
		static bool bLookedUp = false;
		if (!bLookedUp)
		{
			CachedClass = FindClassOnce(TEXT("/Script/UWSocial.UWFactionComponent"));
			bLookedUp = true;
		}
		return CachedClass;
	}

	UClass* GetFactionMatrixSubsystemClass()
	{
		static UClass* CachedClass = nullptr;
		static bool bLookedUp = false;
		if (!bLookedUp)
		{
			CachedClass = FindClassOnce(TEXT("/Script/UWSocial.UWFactionMatrixSubsystem"));
			bLookedUp = true;
		}
		return CachedClass;
	}

	UClass* GetMaterialComponentClass()
	{
		static UClass* CachedClass = nullptr;
		static bool bLookedUp = false;
		if (!bLookedUp)
		{
			CachedClass = FindClassOnce(TEXT("/Script/UWMaterial.UWMaterialComponent"));
			bLookedUp = true;
		}
		return CachedClass;
	}

	UClass* GetProcessComponentClass()
	{
		static UClass* CachedClass = nullptr;
		static bool bLookedUp = false;
		if (!bLookedUp)
		{
			CachedClass = FindClassOnce(TEXT("/Script/UWSimulation.UWProcessComponent"));
			bLookedUp = true;
		}
		return CachedClass;
	}

	/** Return the leaf segment of a gameplay tag for display: e.g.
	 *  UW.Faction.ThievesGuild -> "ThievesGuild". */
	FString TagLeaf(const FGameplayTag& Tag)
	{
		if (!Tag.IsValid())
		{
			return FString();
		}
		const FString S = Tag.ToString();
		int32 LastDot = INDEX_NONE;
		if (S.FindLastChar(TEXT('.'), LastDot))
		{
			return S.Mid(LastDot + 1);
		}
		return S;
	}
}

using namespace UWQuestGenLiveResolverPrivate;

// ============================================================================
// Public API
// ============================================================================

bool UUWQuestGenLiveResolver::TryResolveSymbol(const FString& Symbol, FString& OutValue)
{
	OutValue.Reset();

	// Re-seed each call so successive symbols within one quest don't share state
	// with each other deterministically (caller-side seeding is owned by the
	// Tracery expander itself).
	RandomStream.Initialize(FMath::Rand());

	const FString S = Symbol.TrimStartAndEnd();

	if (S.Equals(TEXT("sick_npc"), ESearchCase::IgnoreCase))
	{
		return ResolveSickNpc(OutValue);
	}
	if (S.Equals(TEXT("wounded_npc"), ESearchCase::IgnoreCase))
	{
		return ResolveWoundedNpc(OutValue);
	}
	if (S.Equals(TEXT("enemy_faction"), ESearchCase::IgnoreCase))
	{
		return ResolveEnemyFaction(OutValue);
	}
	if (S.Equals(TEXT("ally_faction"), ESearchCase::IgnoreCase))
	{
		return ResolveAllyFaction(OutValue);
	}
	if (S.Equals(TEXT("hostile_actor"), ESearchCase::IgnoreCase))
	{
		return ResolveHostileActor(OutValue);
	}
	if (S.Equals(TEXT("infected_location"), ESearchCase::IgnoreCase))
	{
		return ResolveInfectedLocation(OutValue);
	}
	if (S.Equals(TEXT("stranger_npc"), ESearchCase::IgnoreCase))
	{
		return ResolveStrangerNpc(OutValue);
	}
	if (S.Equals(TEXT("burning_object"), ESearchCase::IgnoreCase))
	{
		return ResolveBurningObject(OutValue);
	}
	if (S.Equals(TEXT("dying_plant"), ESearchCase::IgnoreCase))
	{
		return ResolveDyingPlant(OutValue);
	}

	return false;
}

void UUWQuestGenLiveResolver::GetKnownSymbols(TArray<FString>& OutSymbols) const
{
	OutSymbols = {
		TEXT("sick_npc"),
		TEXT("wounded_npc"),
		TEXT("enemy_faction"),
		TEXT("ally_faction"),
		TEXT("hostile_actor"),
		TEXT("infected_location"),
		TEXT("stranger_npc"),
		TEXT("burning_object"),
		TEXT("dying_plant"),
	};
}

// ============================================================================
// Helpers
// ============================================================================

FString UUWQuestGenLiveResolver::DisplayNameOf(AActor* Actor)
{
	if (!IsValid(Actor))
	{
		return FString();
	}
	const FString Name = Actor->GetHumanReadableName();
	return Name.IsEmpty() ? Actor->GetName() : Name;
}

bool UUWQuestGenLiveResolver::FindActorWithConditionTag(const TCHAR* RootTagStr, AActor*& OutActor) const
{
	OutActor = nullptr;

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	UClass* CondCompClass = GetConditionComponentClass();
	if (!CondCompClass)
	{
		return false;
	}

	const FGameplayTag RootTag = FGameplayTag::RequestGameplayTag(FName(RootTagStr), /*ErrorIfNotFound=*/ false);
	if (!RootTag.IsValid())
	{
		return false;
	}

	// HasCondition(FGameplayTag) -> bool. Build a Params struct that mirrors the
	// UFUNCTION signature exactly. FGameplayTag is the first parameter, the
	// return value follows.
	UFunction* HasFn = CondCompClass->FindFunctionByName(FName(TEXT("HasCondition")));
	if (!HasFn)
	{
		return false;
	}

	struct FHasConditionParams
	{
		FGameplayTag ConditionTag;
		bool bReturnValue;
	};

	TArray<AActor*> Candidates;
	Candidates.Reserve(16);

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsValid(Actor))
		{
			continue;
		}
		UActorComponent* Comp = Actor->FindComponentByClass(CondCompClass);
		if (!Comp)
		{
			continue;
		}

		FHasConditionParams Params;
		Params.ConditionTag = RootTag;
		Params.bReturnValue = false;
		Comp->ProcessEvent(HasFn, &Params);

		if (Params.bReturnValue)
		{
			Candidates.Add(Actor);
		}
	}

	if (Candidates.Num() == 0)
	{
		return false;
	}

	OutActor = Candidates[RandomStream.RandRange(0, Candidates.Num() - 1)];
	return true;
}

FGameplayTag UUWQuestGenLiveResolver::GetPlayerFaction() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return FGameplayTag::EmptyTag;
	}

	UClass* FactionCompClass = GetFactionComponentClass();
	if (!FactionCompClass)
	{
		return FGameplayTag::EmptyTag;
	}

	// Use the first non-spectator player controller's pawn.
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}
		APawn* Pawn = PC->GetPawn();
		if (!Pawn)
		{
			continue;
		}
		UActorComponent* Comp = Pawn->FindComponentByClass(FactionCompClass);
		if (!Comp)
		{
			continue;
		}

		// FactionTag is a UPROPERTY on UWFactionComponent. Read via reflection.
		if (FStructProperty* TagProp = FindFProperty<FStructProperty>(FactionCompClass, FName(TEXT("FactionTag"))))
		{
			const FGameplayTag* Ptr = TagProp->ContainerPtrToValuePtr<FGameplayTag>(Comp);
			if (Ptr && Ptr->IsValid())
			{
				return *Ptr;
			}
		}
	}

	return FGameplayTag::EmptyTag;
}

float UUWQuestGenLiveResolver::GetProcessValueReflected(AActor* Actor, const FGameplayTag& ProcessTag) const
{
	if (!IsValid(Actor) || !ProcessTag.IsValid())
	{
		return 0.f;
	}
	UClass* ProcessCompClass = GetProcessComponentClass();
	if (!ProcessCompClass)
	{
		return 0.f;
	}
	UActorComponent* Comp = Actor->FindComponentByClass(ProcessCompClass);
	if (!Comp)
	{
		return 0.f;
	}

	UFunction* Fn = ProcessCompClass->FindFunctionByName(FName(TEXT("GetProcessValue")));
	if (!Fn)
	{
		return 0.f;
	}

	struct FGetProcessValueParams
	{
		FGameplayTag ProcessTag;
		float ReturnValue;
	};

	FGetProcessValueParams Params;
	Params.ProcessTag = ProcessTag;
	Params.ReturnValue = 0.f;
	Comp->ProcessEvent(Fn, &Params);
	return Params.ReturnValue;
}

// ============================================================================
// Symbol resolvers
// ============================================================================

bool UUWQuestGenLiveResolver::ResolveSickNpc(FString& OutValue) const
{
	AActor* Picked = nullptr;
	if (!FindActorWithConditionTag(TEXT("UW.Condition.Disease"), Picked) || !Picked)
	{
		return false;
	}
	OutValue = DisplayNameOf(Picked);
	return !OutValue.IsEmpty();
}

bool UUWQuestGenLiveResolver::ResolveWoundedNpc(FString& OutValue) const
{
	AActor* Picked = nullptr;
	if (!FindActorWithConditionTag(TEXT("UW.Condition.Wound"), Picked) || !Picked)
	{
		return false;
	}
	OutValue = DisplayNameOf(Picked);
	return !OutValue.IsEmpty();
}

bool UUWQuestGenLiveResolver::ResolveEnemyFaction(FString& OutValue) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	UClass* MatrixClass = GetFactionMatrixSubsystemClass();
	if (!MatrixClass)
	{
		return false;
	}
	UWorldSubsystem* RawMatrix = World->GetSubsystemBase(MatrixClass);
	if (!RawMatrix)
	{
		return false;
	}

	const FGameplayTag PlayerFaction = GetPlayerFaction();
	if (!PlayerFaction.IsValid())
	{
		return false;
	}

	// GetReputation(A, B) -> int32
	UFunction* GetRepFn = MatrixClass->FindFunctionByName(FName(TEXT("GetReputation")));
	if (!GetRepFn)
	{
		return false;
	}

	struct FGetReputationParams
	{
		FGameplayTag FactionA;
		FGameplayTag FactionB;
		int32 ReturnValue;
	};

	// GetAllReputations(out array) -> get all known factions for sweep.
	UFunction* GetAllFn = MatrixClass->FindFunctionByName(FName(TEXT("GetAllReputations")));
	if (!GetAllFn)
	{
		return false;
	}

	// Build a parm buffer that allocates the TArray<FUWFactionPair> by using the
	// function's own property layout — this avoids hard-coding FUWFactionPair.
	uint8* Parms = static_cast<uint8*>(FMemory_Alloca(GetAllFn->ParmsSize));
	FMemory::Memzero(Parms, GetAllFn->ParmsSize);
	for (TFieldIterator<FProperty> It(GetAllFn); It; ++It)
	{
		if (It->HasAnyPropertyFlags(CPF_Parm))
		{
			It->InitializeValue_InContainer(Parms);
		}
	}
	RawMatrix->ProcessEvent(GetAllFn, Parms);

	// Walk the TArray reflectively: collect every unique faction that appears,
	// then call GetReputation(Player, X) for each and pick the lowest.
	TSet<FGameplayTag> Factions;

	FArrayProperty* OutArrayProp = nullptr;
	for (TFieldIterator<FProperty> It(GetAllFn); It; ++It)
	{
		if (It->HasAnyPropertyFlags(CPF_OutParm))
		{
			OutArrayProp = CastField<FArrayProperty>(*It);
			if (OutArrayProp)
			{
				break;
			}
		}
	}

	if (OutArrayProp)
	{
		FScriptArrayHelper ArrayHelper(OutArrayProp, OutArrayProp->ContainerPtrToValuePtr<void>(Parms));
		FStructProperty* PairStruct = CastField<FStructProperty>(OutArrayProp->Inner);
		if (PairStruct)
		{
			FStructProperty* FA = FindFProperty<FStructProperty>(PairStruct->Struct, FName(TEXT("FactionA")));
			FStructProperty* FB = FindFProperty<FStructProperty>(PairStruct->Struct, FName(TEXT("FactionB")));
			if (FA && FB)
			{
				const int32 N = ArrayHelper.Num();
				for (int32 i = 0; i < N; ++i)
				{
					uint8* Elem = ArrayHelper.GetRawPtr(i);
					const FGameplayTag* TagA = FA->ContainerPtrToValuePtr<FGameplayTag>(Elem);
					const FGameplayTag* TagB = FB->ContainerPtrToValuePtr<FGameplayTag>(Elem);
					if (TagA && TagA->IsValid() && *TagA != PlayerFaction)
					{
						Factions.Add(*TagA);
					}
					if (TagB && TagB->IsValid() && *TagB != PlayerFaction)
					{
						Factions.Add(*TagB);
					}
				}
			}
		}
	}

	// Destroy parm buffer values (FArrayProperty owns heap memory).
	for (TFieldIterator<FProperty> It(GetAllFn); It; ++It)
	{
		if (It->HasAnyPropertyFlags(CPF_Parm))
		{
			It->DestroyValue_InContainer(Parms);
		}
	}

	if (Factions.Num() == 0)
	{
		return false;
	}

	FGameplayTag Worst;
	int32 WorstRep = MAX_int32;
	for (const FGameplayTag& F : Factions)
	{
		FGetReputationParams P;
		P.FactionA = PlayerFaction;
		P.FactionB = F;
		P.ReturnValue = 0;
		RawMatrix->ProcessEvent(GetRepFn, &P);
		if (P.ReturnValue < WorstRep)
		{
			WorstRep = P.ReturnValue;
			Worst = F;
		}
	}

	if (!Worst.IsValid())
	{
		return false;
	}
	OutValue = TagLeaf(Worst);
	return !OutValue.IsEmpty();
}

bool UUWQuestGenLiveResolver::ResolveAllyFaction(FString& OutValue) const
{
	// Reuse the same scan as enemy_faction but pick the highest rep instead.
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	UClass* MatrixClass = GetFactionMatrixSubsystemClass();
	if (!MatrixClass)
	{
		return false;
	}
	UWorldSubsystem* RawMatrix = World->GetSubsystemBase(MatrixClass);
	if (!RawMatrix)
	{
		return false;
	}
	const FGameplayTag PlayerFaction = GetPlayerFaction();
	if (!PlayerFaction.IsValid())
	{
		return false;
	}

	UFunction* GetRepFn = MatrixClass->FindFunctionByName(FName(TEXT("GetReputation")));
	UFunction* GetAllFn = MatrixClass->FindFunctionByName(FName(TEXT("GetAllReputations")));
	if (!GetRepFn || !GetAllFn)
	{
		return false;
	}

	struct FGetReputationParams
	{
		FGameplayTag FactionA;
		FGameplayTag FactionB;
		int32 ReturnValue;
	};

	uint8* Parms = static_cast<uint8*>(FMemory_Alloca(GetAllFn->ParmsSize));
	FMemory::Memzero(Parms, GetAllFn->ParmsSize);
	for (TFieldIterator<FProperty> It(GetAllFn); It; ++It)
	{
		if (It->HasAnyPropertyFlags(CPF_Parm))
		{
			It->InitializeValue_InContainer(Parms);
		}
	}
	RawMatrix->ProcessEvent(GetAllFn, Parms);

	TSet<FGameplayTag> Factions;
	FArrayProperty* OutArrayProp = nullptr;
	for (TFieldIterator<FProperty> It(GetAllFn); It; ++It)
	{
		if (It->HasAnyPropertyFlags(CPF_OutParm))
		{
			OutArrayProp = CastField<FArrayProperty>(*It);
			if (OutArrayProp)
			{
				break;
			}
		}
	}
	if (OutArrayProp)
	{
		FScriptArrayHelper ArrayHelper(OutArrayProp, OutArrayProp->ContainerPtrToValuePtr<void>(Parms));
		FStructProperty* PairStruct = CastField<FStructProperty>(OutArrayProp->Inner);
		if (PairStruct)
		{
			FStructProperty* FA = FindFProperty<FStructProperty>(PairStruct->Struct, FName(TEXT("FactionA")));
			FStructProperty* FB = FindFProperty<FStructProperty>(PairStruct->Struct, FName(TEXT("FactionB")));
			if (FA && FB)
			{
				const int32 N = ArrayHelper.Num();
				for (int32 i = 0; i < N; ++i)
				{
					uint8* Elem = ArrayHelper.GetRawPtr(i);
					const FGameplayTag* TagA = FA->ContainerPtrToValuePtr<FGameplayTag>(Elem);
					const FGameplayTag* TagB = FB->ContainerPtrToValuePtr<FGameplayTag>(Elem);
					if (TagA && TagA->IsValid() && *TagA != PlayerFaction)
					{
						Factions.Add(*TagA);
					}
					if (TagB && TagB->IsValid() && *TagB != PlayerFaction)
					{
						Factions.Add(*TagB);
					}
				}
			}
		}
	}
	for (TFieldIterator<FProperty> It(GetAllFn); It; ++It)
	{
		if (It->HasAnyPropertyFlags(CPF_Parm))
		{
			It->DestroyValue_InContainer(Parms);
		}
	}
	if (Factions.Num() == 0)
	{
		return false;
	}

	FGameplayTag Best;
	int32 BestRep = MIN_int32;
	for (const FGameplayTag& F : Factions)
	{
		FGetReputationParams P;
		P.FactionA = PlayerFaction;
		P.FactionB = F;
		P.ReturnValue = 0;
		RawMatrix->ProcessEvent(GetRepFn, &P);
		if (P.ReturnValue > BestRep)
		{
			BestRep = P.ReturnValue;
			Best = F;
		}
	}
	if (!Best.IsValid())
	{
		return false;
	}
	OutValue = TagLeaf(Best);
	return !OutValue.IsEmpty();
}

bool UUWQuestGenLiveResolver::ResolveHostileActor(FString& OutValue) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	UClass* FactionCompClass = GetFactionComponentClass();
	UClass* MatrixClass = GetFactionMatrixSubsystemClass();
	if (!FactionCompClass || !MatrixClass)
	{
		return false;
	}
	UWorldSubsystem* RawMatrix = World->GetSubsystemBase(MatrixClass);
	if (!RawMatrix)
	{
		return false;
	}
	const FGameplayTag PlayerFaction = GetPlayerFaction();
	if (!PlayerFaction.IsValid())
	{
		return false;
	}

	UFunction* IsHostileFn = MatrixClass->FindFunctionByName(FName(TEXT("IsHostile")));
	if (!IsHostileFn)
	{
		return false;
	}

	struct FIsHostileParams
	{
		FGameplayTag FactionA;
		FGameplayTag FactionB;
		bool bReturnValue;
	};

	FStructProperty* FactionTagProp = FindFProperty<FStructProperty>(FactionCompClass, FName(TEXT("FactionTag")));

	TArray<AActor*> Candidates;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsValid(Actor))
		{
			continue;
		}
		UActorComponent* Comp = Actor->FindComponentByClass(FactionCompClass);
		if (!Comp || !FactionTagProp)
		{
			continue;
		}
		const FGameplayTag* TagPtr = FactionTagProp->ContainerPtrToValuePtr<FGameplayTag>(Comp);
		if (!TagPtr || !TagPtr->IsValid() || *TagPtr == PlayerFaction)
		{
			continue;
		}
		FIsHostileParams P;
		P.FactionA = PlayerFaction;
		P.FactionB = *TagPtr;
		P.bReturnValue = false;
		RawMatrix->ProcessEvent(IsHostileFn, &P);
		if (P.bReturnValue)
		{
			Candidates.Add(Actor);
		}
	}

	if (Candidates.Num() == 0)
	{
		return false;
	}
	AActor* Picked = Candidates[RandomStream.RandRange(0, Candidates.Num() - 1)];
	OutValue = DisplayNameOf(Picked);
	return !OutValue.IsEmpty();
}

bool UUWQuestGenLiveResolver::ResolveInfectedLocation(FString& OutValue) const
{
	// A "contagion source" in NALWorlds is any actor with an active disease
	// condition — the contagion subsystem picks these as broadcasters. Reuse
	// the same scan and emit its world location.
	AActor* Picked = nullptr;
	if (!FindActorWithConditionTag(TEXT("UW.Condition.Disease"), Picked) || !Picked)
	{
		return false;
	}
	const FVector Loc = Picked->GetActorLocation();
	OutValue = FString::Printf(TEXT("%.0f, %.0f, %.0f"), Loc.X, Loc.Y, Loc.Z);
	return true;
}

bool UUWQuestGenLiveResolver::ResolveStrangerNpc(FString& OutValue) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	UClass* FactionCompClass = GetFactionComponentClass();
	if (!FactionCompClass)
	{
		return false;
	}
	const FGameplayTag PlayerFaction = GetPlayerFaction();
	// PlayerFaction may be invalid — that's fine, every faction-bearing NPC is
	// then a stranger.

	FStructProperty* FactionTagProp = FindFProperty<FStructProperty>(FactionCompClass, FName(TEXT("FactionTag")));

	TArray<AActor*> Candidates;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsValid(Actor))
		{
			continue;
		}
		UActorComponent* Comp = Actor->FindComponentByClass(FactionCompClass);
		if (!Comp || !FactionTagProp)
		{
			continue;
		}
		const FGameplayTag* TagPtr = FactionTagProp->ContainerPtrToValuePtr<FGameplayTag>(Comp);
		// "Stranger" = no faction (None / invalid) OR explicitly Neutral.
		if (!TagPtr || !TagPtr->IsValid())
		{
			Candidates.Add(Actor);
			continue;
		}
		const FString TagStr = TagPtr->ToString();
		if (TagStr.Equals(TEXT("UW.Faction.Neutral"), ESearchCase::IgnoreCase)
			|| (PlayerFaction.IsValid() && *TagPtr == PlayerFaction))
		{
			// Skip same-faction "strangers" — they aren't really strangers.
			if (*TagPtr == PlayerFaction)
			{
				continue;
			}
			Candidates.Add(Actor);
		}
	}

	if (Candidates.Num() == 0)
	{
		return false;
	}
	AActor* Picked = Candidates[RandomStream.RandRange(0, Candidates.Num() - 1)];
	OutValue = DisplayNameOf(Picked);
	return !OutValue.IsEmpty();
}

bool UUWQuestGenLiveResolver::ResolveBurningObject(FString& OutValue) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	UClass* MaterialCompClass = GetMaterialComponentClass();
	if (!MaterialCompClass)
	{
		return false;
	}

	const FGameplayTag FireTag = FGameplayTag::RequestGameplayTag(
		FName(TEXT("UW.Material.Effect.Fire")), /*ErrorIfNotFound=*/ false);
	if (!FireTag.IsValid())
	{
		return false;
	}

	FStructProperty* MaterialTagProp = FindFProperty<FStructProperty>(MaterialCompClass, FName(TEXT("MaterialTag")));
	if (!MaterialTagProp)
	{
		return false;
	}

	TArray<AActor*> Candidates;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsValid(Actor))
		{
			continue;
		}
		UActorComponent* Comp = Actor->FindComponentByClass(MaterialCompClass);
		if (!Comp)
		{
			// Also accept actors that carry the fire tag directly via the
			// IGameplayTagAssetInterface (some primitives publish ownership tags
			// this way rather than running a material component).
			if (const IGameplayTagAssetInterface* TagOwner = Cast<IGameplayTagAssetInterface>(Actor))
			{
				FGameplayTagContainer OwnedTags;
				TagOwner->GetOwnedGameplayTags(OwnedTags);
				if (OwnedTags.HasTag(FireTag))
				{
					Candidates.Add(Actor);
				}
			}
			continue;
		}
		const FGameplayTag* TagPtr = MaterialTagProp->ContainerPtrToValuePtr<FGameplayTag>(Comp);
		if (TagPtr && TagPtr->IsValid() && TagPtr->MatchesTag(FireTag))
		{
			Candidates.Add(Actor);
		}
	}

	if (Candidates.Num() == 0)
	{
		return false;
	}
	AActor* Picked = Candidates[RandomStream.RandRange(0, Candidates.Num() - 1)];
	OutValue = DisplayNameOf(Picked);
	return !OutValue.IsEmpty();
}

bool UUWQuestGenLiveResolver::ResolveDyingPlant(FString& OutValue) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	UClass* ProcessCompClass = GetProcessComponentClass();
	if (!ProcessCompClass)
	{
		return false;
	}

	const FGameplayTag RotTag = FGameplayTag::RequestGameplayTag(
		FName(TEXT("UW.Process.Rot")), /*ErrorIfNotFound=*/ false);
	if (!RotTag.IsValid())
	{
		return false;
	}

	// "High rot" threshold: process values are typically 0..100. Pick anything
	// past 50% as a candidate, then bias toward the worst.
	constexpr float kRotThreshold = 50.f;

	AActor* WorstActor = nullptr;
	float WorstValue = kRotThreshold;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsValid(Actor))
		{
			continue;
		}
		if (!Actor->FindComponentByClass(ProcessCompClass))
		{
			continue;
		}
		const float V = GetProcessValueReflected(Actor, RotTag);
		if (V > WorstValue)
		{
			WorstValue = V;
			WorstActor = Actor;
		}
	}

	if (!WorstActor)
	{
		return false;
	}
	OutValue = DisplayNameOf(WorstActor);
	return !OutValue.IsEmpty();
}
