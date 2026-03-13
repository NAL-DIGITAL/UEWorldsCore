// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWEmoteTypes.h"
#include "UWEmoteComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEmoteStarted, const FUWEmoteDefinition&, Emote);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnEmoteStopped);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEmoteUnlocked, const FUWEmoteDefinition&, Emote);

/**
 * Emote component - handles playing emotes/animations
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class UEWORLDSGAMEPLAY_API UUWEmoteComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWEmoteComponent();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- Playing Emotes ---

	// Play emote by ID
	UFUNCTION(BlueprintCallable, Category = "Emote")
	bool PlayEmote(FName EmoteID);

	// Play emote from definition
	UFUNCTION(BlueprintCallable, Category = "Emote")
	bool PlayEmoteFromDefinition(const FUWEmoteDefinition& Emote);

	// Stop current emote
	UFUNCTION(BlueprintCallable, Category = "Emote")
	void StopEmote();

	// Is playing emote
	UFUNCTION(BlueprintCallable, Category = "Emote")
	bool IsPlayingEmote() const { return bIsPlayingEmote; }

	// Get current emote
	UFUNCTION(BlueprintCallable, Category = "Emote")
	FUWEmoteDefinition GetCurrentEmote() const { return CurrentEmote; }

	// Can play emote (checks if in valid state)
	UFUNCTION(BlueprintCallable, Category = "Emote")
	bool CanPlayEmote() const;

	// --- Emote Wheel ---

	// Play emote from wheel slot
	UFUNCTION(BlueprintCallable, Category = "Emote")
	bool PlayEmoteFromWheel(int32 WheelIndex, int32 SlotIndex);

	// Get emote wheels
	UFUNCTION(BlueprintCallable, Category = "Emote")
	TArray<FUWEmoteWheel> GetEmoteWheels() const { return EmoteWheels; }

	// Set emote wheel slot
	UFUNCTION(BlueprintCallable, Category = "Emote")
	void SetEmoteWheelSlot(int32 WheelIndex, int32 SlotIndex, FName EmoteID);

	// Create new emote wheel
	UFUNCTION(BlueprintCallable, Category = "Emote")
	void CreateEmoteWheel(const FString& WheelName);

	// Get current wheel index
	UFUNCTION(BlueprintCallable, Category = "Emote")
	int32 GetCurrentWheelIndex() const { return CurrentWheelIndex; }

	// Set current wheel index
	UFUNCTION(BlueprintCallable, Category = "Emote")
	void SetCurrentWheelIndex(int32 Index);

	// --- Emote Library ---

	// Get all emotes
	UFUNCTION(BlueprintCallable, Category = "Emote")
	TArray<FUWEmoteDefinition> GetAllEmotes() const;

	// Get emotes by category
	UFUNCTION(BlueprintCallable, Category = "Emote")
	TArray<FUWEmoteDefinition> GetEmotesByCategory(EUWEmoteCategory Category) const;

	// Get owned emotes
	UFUNCTION(BlueprintCallable, Category = "Emote")
	TArray<FUWEmoteDefinition> GetOwnedEmotes() const;

	// Owns emote
	UFUNCTION(BlueprintCallable, Category = "Emote")
	bool OwnsEmote(FName EmoteID) const;

	// Unlock emote
	UFUNCTION(BlueprintCallable, Category = "Emote")
	bool UnlockEmote(FName EmoteID);

	// Get emote definition
	UFUNCTION(BlueprintCallable, Category = "Emote")
	bool GetEmoteDefinition(FName EmoteID, FUWEmoteDefinition& OutEmote) const;

	// --- Favorites ---

	// Get favorite emotes
	UFUNCTION(BlueprintCallable, Category = "Emote")
	TArray<FName> GetFavoriteEmotes() const { return FavoriteEmotes; }

	// Add favorite
	UFUNCTION(BlueprintCallable, Category = "Emote")
	void AddFavoriteEmote(FName EmoteID);

	// Remove favorite
	UFUNCTION(BlueprintCallable, Category = "Emote")
	void RemoveFavoriteEmote(FName EmoteID);

	// Is favorite
	UFUNCTION(BlueprintCallable, Category = "Emote")
	bool IsFavoriteEmote(FName EmoteID) const;

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Emote|Events")
	FOnEmoteStarted OnEmoteStarted;

	UPROPERTY(BlueprintAssignable, Category = "Emote|Events")
	FOnEmoteStopped OnEmoteStopped;

	UPROPERTY(BlueprintAssignable, Category = "Emote|Events")
	FOnEmoteUnlocked OnEmoteUnlocked;

protected:
	// Is playing emote
	UPROPERTY(ReplicatedUsing = OnRep_IsPlayingEmote)
	bool bIsPlayingEmote = false;

	// Current emote ID (for replication)
	UPROPERTY(ReplicatedUsing = OnRep_CurrentEmoteID)
	FName CurrentEmoteID;

	// Current emote definition
	UPROPERTY()
	FUWEmoteDefinition CurrentEmote;

	// All emote definitions
	UPROPERTY()
	TMap<FName, FUWEmoteDefinition> EmoteLibrary;

	// Owned emotes
	UPROPERTY()
	TSet<FName> OwnedEmotes;

	// Emote wheels
	UPROPERTY()
	TArray<FUWEmoteWheel> EmoteWheels;

	// Current wheel index
	UPROPERTY()
	int32 CurrentWheelIndex = 0;

	// Favorite emotes
	UPROPERTY()
	TArray<FName> FavoriteEmotes;

	// Spawned prop
	UPROPERTY()
	TWeakObjectPtr<AActor> SpawnedProp;

	// Animation component reference
	UPROPERTY()
	TWeakObjectPtr<USkeletalMeshComponent> MeshComponent;

	// Rep notifies
	UFUNCTION()
	void OnRep_IsPlayingEmote();

	UFUNCTION()
	void OnRep_CurrentEmoteID();

	// Internal play emote
	void Internal_PlayEmote(const FUWEmoteDefinition& Emote);

	// Internal stop emote
	void Internal_StopEmote();

	// Animation finished callback
	UFUNCTION()
	void OnMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	// Initialize default emotes
	void InitializeDefaultEmotes();

	// Initialize default wheels
	void InitializeDefaultWheels();

	// Find skeletal mesh component
	USkeletalMeshComponent* FindMeshComponent() const;

	// Load/save data
	void LoadData();
	void SaveData();
};
