// Copyright NALWorlds Team. All Rights Reserved.

#include "Dialogue/UWInkSimulationBridge.h"

#include "EngineUtils.h"
#include "GameplayTagContainer.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/Class.h"
#include "UObject/UnrealType.h"

#include "Inkpot/InkpotStory.h"
#include "Inkpot/InkpotValueLibrary.h"

// We deliberately do NOT include the UWPsych / UWBio / UWProgression headers
// here — those modules are reached via runtime UClass reflection so UWSocial's
// Build.cs does not need to depend on them (and so dialogue still works when
// any of those modules are stripped from a custom build).

namespace
{
	// Cached UClass lookups — first call after the relevant module loads is the
	// only one that pays the FindObject<UClass> cost.
	UClass* GetUWClass(UClass*& Cache, const TCHAR* ScriptPath)
	{
		if (!Cache)
		{
			Cache = FindObject<UClass>(nullptr, ScriptPath);
		}
		return Cache;
	}

	/** Resolve the AbilitySystemComponent on an actor without a link-time GAS dep here. */
	UActorComponent* FindASC(AActor* Actor)
	{
		if (!Actor) return nullptr;
		static UClass* ASCClass = nullptr;
		UClass* C = GetUWClass(ASCClass, TEXT("/Script/GameplayAbilities.AbilitySystemComponent"));
		if (!C) return nullptr;
		return Actor->FindComponentByClass(C);
	}

	/**
	 * Walk an ASC's SpawnedAttributes array and return the first attribute set
	 * whose class is (or subclasses) AttributeSetClass.
	 */
	UObject* FindAttributeSet(UActorComponent* ASC, UClass* AttributeSetClass)
	{
		if (!ASC || !AttributeSetClass) return nullptr;
		FArrayProperty* SpawnedProp = FindFProperty<FArrayProperty>(ASC->GetClass(), FName(TEXT("SpawnedAttributes")));
		if (!SpawnedProp) return nullptr;
		FScriptArrayHelper Helper(SpawnedProp, SpawnedProp->ContainerPtrToValuePtr<void>(ASC));
		FObjectProperty* Inner = CastField<FObjectProperty>(SpawnedProp->Inner);
		if (!Inner) return nullptr;
		const int32 N = Helper.Num();
		for (int32 i = 0; i < N; ++i)
		{
			UObject* Set = Inner->GetObjectPropertyValue(Helper.GetRawPtr(i));
			if (Set && Set->IsA(AttributeSetClass))
			{
				return Set;
			}
		}
		return nullptr;
	}

	/** Read FGameplayAttributeData::CurrentValue (the runtime-modified value) by attribute name. */
	bool ReadAttributeCurrent(UObject* AttribSet, const TCHAR* AttribName, float& OutValue)
	{
		if (!AttribSet) return false;
		FStructProperty* AttribProp = FindFProperty<FStructProperty>(AttribSet->GetClass(), FName(AttribName));
		if (!AttribProp) return false;
		void* AttribData = AttribProp->ContainerPtrToValuePtr<void>(AttribSet);
		if (!AttribData) return false;
		FFloatProperty* CurrentProp = FindFProperty<FFloatProperty>(AttribProp->Struct, FName(TEXT("CurrentValue")));
		if (!CurrentProp) return false;
		OutValue = CurrentProp->GetFloatingPointPropertyValue(CurrentProp->ContainerPtrToValuePtr<void>(AttribData));
		return true;
	}

	/** Map "anger" / "joy" / ... → the matching attribute property name on UWEmotionAttributeSet. */
	const TCHAR* EmotionAxisToAttribName(const FString& Axis)
	{
		const FString A = Axis.ToLower();
		if (A == TEXT("joy"))           return TEXT("Joy");
		if (A == TEXT("sad") || A == TEXT("sadness")) return TEXT("Sadness");
		if (A == TEXT("anger") || A == TEXT("angry"))    return TEXT("Anger");
		if (A == TEXT("fear"))          return TEXT("Fear");
		if (A == TEXT("trust"))         return TEXT("Trust");
		if (A == TEXT("disgust"))       return TEXT("Disgust");
		if (A == TEXT("surprise"))      return TEXT("Surprise");
		if (A == TEXT("anticipation") || A == TEXT("anticipate")) return TEXT("Anticipation");
		return nullptr;
	}
}

UUWInkSimulationBridge::UUWInkSimulationBridge()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWInkSimulationBridge::RegisterOn(UInkpotStory* Story, AActor* DialogueOwner)
{
	if (!Story)
	{
		return;
	}

	// Unbind any previous registration first so we never double-bind.
	UnregisterFrom(CachedStory.Get());

	CachedStory = Story;
	CachedDialogueOwner = DialogueOwner;

	FInkpotExternalFunction Func;

	Func.BindDynamic(this, &UUWInkSimulationBridge::Ink_Emotion);
	Story->BindExternalFunction(TEXT("emotion"), Func, /*bLookAheadSafe=*/true);

	Func.BindDynamic(this, &UUWInkSimulationBridge::Ink_DominantEmotion);
	Story->BindExternalFunction(TEXT("dominant_emotion"), Func, true);

	Func.BindDynamic(this, &UUWInkSimulationBridge::Ink_Remembers);
	Story->BindExternalFunction(TEXT("remembers"), Func, true);

	Func.BindDynamic(this, &UUWInkSimulationBridge::Ink_FactionRep);
	Story->BindExternalFunction(TEXT("faction_rep"), Func, true);

	Func.BindDynamic(this, &UUWInkSimulationBridge::Ink_HasCondition);
	Story->BindExternalFunction(TEXT("has_condition"), Func, true);

	Func.BindDynamic(this, &UUWInkSimulationBridge::Ink_ConditionSeverity);
	Story->BindExternalFunction(TEXT("condition_severity"), Func, true);
}

void UUWInkSimulationBridge::UnregisterFrom(UInkpotStory* Story)
{
	if (!Story)
	{
		// Allow nullptr to drop our local refs without touching any story.
		CachedStory.Reset();
		CachedDialogueOwner.Reset();
		return;
	}

	Story->UnbindExternalFunction(TEXT("emotion"));
	Story->UnbindExternalFunction(TEXT("dominant_emotion"));
	Story->UnbindExternalFunction(TEXT("remembers"));
	Story->UnbindExternalFunction(TEXT("faction_rep"));
	Story->UnbindExternalFunction(TEXT("has_condition"));
	Story->UnbindExternalFunction(TEXT("condition_severity"));

	if (CachedStory.Get() == Story)
	{
		CachedStory.Reset();
		CachedDialogueOwner.Reset();
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// Ink delegate entry points
// ─────────────────────────────────────────────────────────────────────────────

FInkpotValue UUWInkSimulationBridge::Ink_Emotion(const TArray<FInkpotValue>& Values)
{
	if (Values.Num() < 2)
	{
		return UInkpotValueLibrary::MakeFloatInkpotValue(0.0f);
	}
	const FString NpcId = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 0);
	const FString Axis  = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 1);
	return UInkpotValueLibrary::MakeFloatInkpotValue(HandleEmotionQuery(NpcId, Axis));
}

FInkpotValue UUWInkSimulationBridge::Ink_DominantEmotion(const TArray<FInkpotValue>& Values)
{
	const FString NpcId = Values.Num() > 0
		? UInkpotValueLibrary::InkpotArrayValueAsString(Values, 0)
		: FString();
	return UInkpotValueLibrary::MakeStringInkpotValue(HandleDominantEmotionQuery(NpcId));
}

FInkpotValue UUWInkSimulationBridge::Ink_Remembers(const TArray<FInkpotValue>& Values)
{
	if (Values.Num() < 2)
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}
	const FString NpcId       = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 0);
	const FString EventTagStr = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 1);
	const FString Instigator  = Values.Num() > 2
		? UInkpotValueLibrary::InkpotArrayValueAsString(Values, 2)
		: FString();
	return UInkpotValueLibrary::MakeBoolInkpotValue(HandleRemembersQuery(NpcId, EventTagStr, Instigator));
}

FInkpotValue UUWInkSimulationBridge::Ink_FactionRep(const TArray<FInkpotValue>& Values)
{
	if (Values.Num() < 2)
	{
		return UInkpotValueLibrary::MakeIntInkpotValue(0);
	}
	const FString A = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 0);
	const FString B = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 1);
	return UInkpotValueLibrary::MakeIntInkpotValue(HandleFactionRepQuery(A, B));
}

FInkpotValue UUWInkSimulationBridge::Ink_HasCondition(const TArray<FInkpotValue>& Values)
{
	if (Values.Num() < 2)
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}
	const FString NpcId        = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 0);
	const FString ConditionTag = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 1);
	return UInkpotValueLibrary::MakeBoolInkpotValue(HandleHasConditionQuery(NpcId, ConditionTag));
}

FInkpotValue UUWInkSimulationBridge::Ink_ConditionSeverity(const TArray<FInkpotValue>& Values)
{
	if (Values.Num() < 2)
	{
		return UInkpotValueLibrary::MakeFloatInkpotValue(0.0f);
	}
	const FString NpcId        = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 0);
	const FString ConditionTag = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 1);
	return UInkpotValueLibrary::MakeFloatInkpotValue(HandleConditionSeverityQuery(NpcId, ConditionTag));
}

// ─────────────────────────────────────────────────────────────────────────────
// Query handlers (reflection-based, return safe defaults if module not loaded)
// ─────────────────────────────────────────────────────────────────────────────

float UUWInkSimulationBridge::HandleEmotionQuery(const FString& NpcId, const FString& EmotionAxis) const
{
	AActor* Actor = ResolveActor(NpcId, CachedDialogueOwner.Get());
	if (!Actor) return 0.0f;

	const TCHAR* AttribName = EmotionAxisToAttribName(EmotionAxis);
	if (!AttribName) return 0.0f;

	UActorComponent* ASC = FindASC(Actor);
	if (!ASC) return 0.0f;

	static UClass* EmotionSetClass = nullptr;
	UClass* SetClass = GetUWClass(EmotionSetClass, TEXT("/Script/UWPsych.UWEmotionAttributeSet"));
	if (!SetClass) return 0.0f;

	UObject* AttribSet = FindAttributeSet(ASC, SetClass);
	if (!AttribSet) return 0.0f;

	float Out = 0.0f;
	if (!ReadAttributeCurrent(AttribSet, AttribName, Out))
	{
		return 0.0f;
	}
	return Out;
}

FString UUWInkSimulationBridge::HandleDominantEmotionQuery(const FString& NpcId) const
{
	AActor* Actor = ResolveActor(NpcId, CachedDialogueOwner.Get());
	if (!Actor) return FString();

	static UClass* EmotionCompClass = nullptr;
	UClass* CompClass = GetUWClass(EmotionCompClass, TEXT("/Script/UWPsych.UWPsychEmotionComponent"));
	if (!CompClass) return FString();

	UActorComponent* Comp = Actor->FindComponentByClass(CompClass);
	if (!Comp) return FString();

	UFunction* Fn = Comp->FindFunction(FName(TEXT("GetDominantEmotion")));
	if (!Fn) return FString();

	struct FParams { FGameplayTag Result; };
	FParams Params;
	Comp->ProcessEvent(Fn, &Params);
	if (!Params.Result.IsValid()) return FString();

	// Return just the leaf segment (e.g. "Anger" from "UW.Emotion.Anger") so Ink
	// scripts can compare with cheap string equality.
	const FString Full = Params.Result.ToString();
	int32 LastDot = INDEX_NONE;
	if (Full.FindLastChar(TEXT('.'), LastDot) && LastDot + 1 < Full.Len())
	{
		return Full.RightChop(LastDot + 1);
	}
	return Full;
}

bool UUWInkSimulationBridge::HandleRemembersQuery(const FString& NpcId, const FString& EventTagStr, const FString& InstigatorName) const
{
	AActor* Actor = ResolveActor(NpcId, CachedDialogueOwner.Get());
	if (!Actor) return false;

	static UClass* MemCompClass = nullptr;
	UClass* CompClass = GetUWClass(MemCompClass, TEXT("/Script/UWPsych.UWMemoryComponent"));
	if (!CompClass) return false;

	UActorComponent* Comp = Actor->FindComponentByClass(CompClass);
	if (!Comp) return false;

	UFunction* Fn = Comp->FindFunction(FName(TEXT("Remembers")));
	if (!Fn) return false;

	// Layout MUST match UUWMemoryComponent::Remembers(FGameplayTag EventTag, FName InstigatorName) const → bool.
	struct FParams
	{
		FGameplayTag EventTag;
		FName        InstigatorName;
		bool         bResult;
	};
	FParams P;
	P.EventTag       = FGameplayTag::RequestGameplayTag(FName(*EventTagStr), /*ErrorIfNotFound=*/false);
	P.InstigatorName = InstigatorName.IsEmpty() ? NAME_None : FName(*InstigatorName);
	P.bResult        = false;
	Comp->ProcessEvent(Fn, &P);
	return P.bResult;
}

int32 UUWInkSimulationBridge::HandleFactionRepQuery(const FString& FactionA, const FString& FactionB) const
{
	UWorld* World = GetWorld();
	if (!World) return 0;

	static UClass* MatrixClass = nullptr;
	UClass* SubClass = GetUWClass(MatrixClass, TEXT("/Script/UWSocial.UWFactionMatrixSubsystem"));
	if (!SubClass) return 0;

	UWorldSubsystem* Sub = Cast<UWorldSubsystem>(World->GetSubsystemBase(SubClass));
	if (!Sub) return 0;

	UFunction* Fn = Sub->FindFunction(FName(TEXT("GetReputation")));
	if (!Fn) return 0;

	struct FParams
	{
		FGameplayTag FactionA;
		FGameplayTag FactionB;
		int32        Result;
	};
	FParams P;
	P.FactionA = FGameplayTag::RequestGameplayTag(FName(*FactionA), false);
	P.FactionB = FGameplayTag::RequestGameplayTag(FName(*FactionB), false);
	P.Result   = 0;
	Sub->ProcessEvent(Fn, &P);
	return P.Result;
}

bool UUWInkSimulationBridge::HandleHasConditionQuery(const FString& NpcId, const FString& ConditionTagStr) const
{
	AActor* Actor = ResolveActor(NpcId, CachedDialogueOwner.Get());
	if (!Actor) return false;

	static UClass* CondCompClass = nullptr;
	UClass* CompClass = GetUWClass(CondCompClass, TEXT("/Script/UWBio.UWConditionComponent"));
	if (!CompClass) return false;

	UActorComponent* Comp = Actor->FindComponentByClass(CompClass);
	if (!Comp) return false;

	UFunction* Fn = Comp->FindFunction(FName(TEXT("HasCondition")));
	if (!Fn) return false;

	struct FParams
	{
		FGameplayTag ConditionTag;
		bool         bResult;
	};
	FParams P;
	P.ConditionTag = FGameplayTag::RequestGameplayTag(FName(*ConditionTagStr), false);
	P.bResult      = false;
	Comp->ProcessEvent(Fn, &P);
	return P.bResult;
}

float UUWInkSimulationBridge::HandleConditionSeverityQuery(const FString& NpcId, const FString& ConditionTagStr) const
{
	AActor* Actor = ResolveActor(NpcId, CachedDialogueOwner.Get());
	if (!Actor) return 0.0f;

	static UClass* CondCompClass = nullptr;
	UClass* CompClass = GetUWClass(CondCompClass, TEXT("/Script/UWBio.UWConditionComponent"));
	if (!CompClass) return 0.0f;

	UActorComponent* Comp = Actor->FindComponentByClass(CompClass);
	if (!Comp) return 0.0f;

	UFunction* Fn = Comp->FindFunction(FName(TEXT("GetConditionSeverity")));
	if (!Fn) return 0.0f;

	struct FParams
	{
		FGameplayTag ConditionTag;
		float        Result;
	};
	FParams P;
	P.ConditionTag = FGameplayTag::RequestGameplayTag(FName(*ConditionTagStr), false);
	P.Result       = 0.0f;
	Comp->ProcessEvent(Fn, &P);
	return P.Result;
}

AActor* UUWInkSimulationBridge::ResolveActor(const FString& Id, AActor* Fallback) const
{
	if (Id.IsEmpty() || Id.Equals(TEXT("self"), ESearchCase::IgnoreCase) || Id.Equals(TEXT("npc"), ESearchCase::IgnoreCase))
	{
		return Fallback;
	}

	UWorld* World = GetWorld();
	if (Id.Equals(TEXT("player"), ESearchCase::IgnoreCase))
	{
		if (World)
		{
			if (APawn* P = UGameplayStatics::GetPlayerPawn(World, 0))
			{
				return P;
			}
		}
		return Fallback;
	}

	if (World)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* A = *It;
			if (A && A->GetFName().ToString().Equals(Id, ESearchCase::IgnoreCase))
			{
				return A;
			}
		}
	}
	return Fallback;
}
