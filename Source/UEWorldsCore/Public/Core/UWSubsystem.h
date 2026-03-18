// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWSubsystem.generated.h"

class AUWPrimitive;

USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWEventPayload
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite)
	FName EventID;

	UPROPERTY(BlueprintReadWrite)
	AActor* Instigator = nullptr;

	UPROPERTY(BlueprintReadWrite)
	AActor* Target = nullptr;

	UPROPERTY(BlueprintReadWrite)
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadWrite)
	float Value = 0.0f;

	UPROPERTY(BlueprintReadWrite)
	FGameplayTagContainer Tags;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWEventDelegate, const FUWEventPayload&, Payload);

/**
 * UWSubsystem - Central brain of UE Worlds system.
 * Manages primitives, events, world state, and metrics.
 * Lives in GameInstance - persists across level loads.
 */
UCLASS()
class UEWORLDSCORE_API UUWSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Get subsystem from world context */
	UFUNCTION(BlueprintPure, Category = "UE Worlds", meta = (WorldContext = "WorldContextObject"))
	static UUWSubsystem* Get(const UObject* WorldContextObject);

	// USubsystem interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	// ========== Primitive Registration ==========

	/** Register a primitive with the system */
	UFUNCTION(BlueprintCallable, Category = "UE Worlds|Primitives")
	void RegisterPrimitive(AUWPrimitive* Primitive);

	/** Unregister a primitive */
	UFUNCTION(BlueprintCallable, Category = "UE Worlds|Primitives")
	void UnregisterPrimitive(AUWPrimitive* Primitive);

	/** Find primitive by ID */
	UFUNCTION(BlueprintPure, Category = "UE Worlds|Primitives")
	AUWPrimitive* FindPrimitiveByID(FName PrimitiveID) const;

	/** Find all primitives with a specific tag */
	UFUNCTION(BlueprintPure, Category = "UE Worlds|Primitives")
	TArray<AUWPrimitive*> FindPrimitivesWithTag(FGameplayTag Tag) const;

	/** Get all registered primitives */
	UFUNCTION(BlueprintPure, Category = "UE Worlds|Primitives")
	TArray<AUWPrimitive*> GetAllPrimitives() const;

	// ========== Event System ==========

	/** Broadcast an event to all listeners.
	 *  @deprecated Use UUWGameplayMessageSubsystem::BroadcastMessage with GameplayTag channels instead.
	 *  This method still works but also forwards to the new message subsystem. */
	UE_DEPRECATED(5.7, "Use UUWGameplayMessageSubsystem::BroadcastMessage instead.")
	UFUNCTION(BlueprintCallable, Category = "UE Worlds|Events", meta = (DeprecatedFunction, DeprecationMessage = "Use UUWGameplayMessageSubsystem::BroadcastMessage instead."))
	void BroadcastEvent(FName EventID, const FUWEventPayload& Payload);

	/** Event delegate - bind to receive all events.
	 *  @deprecated Use UUWGameplayMessageSubsystem::ListenForMessage instead. */
	UPROPERTY(BlueprintAssignable, Category = "UE Worlds|Events")
	FUWEventDelegate OnEventBroadcast;

	// ========== World State ==========

	/** Get a world state value */
	UFUNCTION(BlueprintPure, Category = "UE Worlds|State")
	float GetWorldStateFloat(FName StateKey, float DefaultValue = 0.0f) const;

	/** Set a world state value */
	UFUNCTION(BlueprintCallable, Category = "UE Worlds|State")
	void SetWorldStateFloat(FName StateKey, float Value);

	/** Check if world state exists */
	UFUNCTION(BlueprintPure, Category = "UE Worlds|State")
	bool HasWorldState(FName StateKey) const;

protected:
	/** Registered primitives by ID */
	UPROPERTY()
	TMap<FName, TObjectPtr<AUWPrimitive>> RegisteredPrimitives;

	/** Primitives indexed by tag */
	TMultiMap<FGameplayTag, TWeakObjectPtr<AUWPrimitive>> PrimitivesByTag;

	/** World state storage */
	UPROPERTY()
	TMap<FName, float> WorldStateFloats;
};
