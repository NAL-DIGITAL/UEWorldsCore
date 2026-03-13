// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWSubsystem.h"
#include "Primitives/UWPrimitive.h"
#include "UEWorldsCore.h"

UUWSubsystem* UUWSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	if (!World)
	{
		return nullptr;
	}

	const UGameInstance* GameInstance = World->GetGameInstance();
	if (!GameInstance)
	{
		return nullptr;
	}

	return GameInstance->GetSubsystem<UUWSubsystem>();
}

void UUWSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUEWorldsCore, Log, TEXT("UWSubsystem initialized"));
}

void UUWSubsystem::Deinitialize()
{
	RegisteredPrimitives.Empty();
	PrimitivesByTag.Empty();
	WorldStateFloats.Empty();

	UE_LOG(LogUEWorldsCore, Log, TEXT("UWSubsystem deinitialized"));
	Super::Deinitialize();
}

bool UUWSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return true;
}

void UUWSubsystem::RegisterPrimitive(AUWPrimitive* Primitive)
{
	if (!Primitive)
	{
		return;
	}

	const FName PrimitiveID = Primitive->GetPrimitiveID();
	if (PrimitiveID.IsNone())
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Attempted to register primitive with no ID: %s"), *Primitive->GetName());
		return;
	}

	if (RegisteredPrimitives.Contains(PrimitiveID))
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Primitive with ID '%s' already registered"), *PrimitiveID.ToString());
		return;
	}

	RegisteredPrimitives.Add(PrimitiveID, Primitive);

	// Index by tags
	FGameplayTagContainer Tags;
	Primitive->GetOwnedGameplayTags(Tags);
	for (const FGameplayTag& Tag : Tags)
	{
		PrimitivesByTag.Add(Tag, Primitive);
	}

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Registered primitive: %s"), *PrimitiveID.ToString());
}

void UUWSubsystem::UnregisterPrimitive(AUWPrimitive* Primitive)
{
	if (!Primitive)
	{
		return;
	}

	const FName PrimitiveID = Primitive->GetPrimitiveID();
	if (RegisteredPrimitives.Remove(PrimitiveID) > 0)
	{
		// Remove from tag index
		FGameplayTagContainer Tags;
		Primitive->GetOwnedGameplayTags(Tags);
		for (const FGameplayTag& Tag : Tags)
		{
			PrimitivesByTag.Remove(Tag, Primitive);
		}

		UE_LOG(LogUEWorldsCore, Verbose, TEXT("Unregistered primitive: %s"), *PrimitiveID.ToString());
	}
}

AUWPrimitive* UUWSubsystem::FindPrimitiveByID(FName PrimitiveID) const
{
	const TObjectPtr<AUWPrimitive>* Found = RegisteredPrimitives.Find(PrimitiveID);
	return Found ? Found->Get() : nullptr;
}

TArray<AUWPrimitive*> UUWSubsystem::FindPrimitivesWithTag(FGameplayTag Tag) const
{
	TArray<AUWPrimitive*> Result;
	TArray<TWeakObjectPtr<AUWPrimitive>> WeakPrimitives;
	PrimitivesByTag.MultiFind(Tag, WeakPrimitives);

	for (const TWeakObjectPtr<AUWPrimitive>& WeakPrimitive : WeakPrimitives)
	{
		if (AUWPrimitive* Primitive = WeakPrimitive.Get())
		{
			Result.Add(Primitive);
		}
	}

	return Result;
}

TArray<AUWPrimitive*> UUWSubsystem::GetAllPrimitives() const
{
	TArray<AUWPrimitive*> Result;
	Result.Reserve(RegisteredPrimitives.Num());
	for (const auto& Pair : RegisteredPrimitives)
	{
		if (Pair.Value)
		{
			Result.Add(Pair.Value.Get());
		}
	}
	return Result;
}

void UUWSubsystem::BroadcastEvent(FName EventID, const FUWEventPayload& Payload)
{
	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Broadcasting event: %s"), *EventID.ToString());
	OnEventBroadcast.Broadcast(Payload);
}

float UUWSubsystem::GetWorldStateFloat(FName StateKey, float DefaultValue) const
{
	const float* Found = WorldStateFloats.Find(StateKey);
	return Found ? *Found : DefaultValue;
}

void UUWSubsystem::SetWorldStateFloat(FName StateKey, float Value)
{
	WorldStateFloats.Add(StateKey, Value);
}

bool UUWSubsystem::HasWorldState(FName StateKey) const
{
	return WorldStateFloats.Contains(StateKey);
}
