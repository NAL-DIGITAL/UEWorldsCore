// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Creator/UWWorldFormat.h"
#include "UWCreatorSubsystem.generated.h"

class UUWCommandHistory;
class UUWCreatorCommand;
class UUWProgressiveLoader;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWWorldChangedDelegate, const FString&, ChangeDescription);

/**
 * Central creator subsystem — orchestrates all world editing operations.
 * UWorldSubsystem: tied to current level, invalidated on level change.
 * Uses UUWSubsystem for primitive registration (do not duplicate tracking).
 */
UCLASS()
class UWCREATOR_API UUWCreatorSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ===== High-Level Operations =====

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	FString SpawnActor(const FString& ClassPath, FVector Location, FRotator Rotation = FRotator::ZeroRotator);

	/** Overload with initial properties. Not exposed to Blueprint due to TMap default-param UHT limitation. */
	FString SpawnActor(const FString& ClassPath, FVector Location, FRotator Rotation,
		const TMap<FString, FUWPropertyValue>& Properties);

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	bool DeleteActor(const FString& ActorID);

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	bool TransformActor(const FString& ActorID, FVector Location, FRotator Rotation, FVector Scale);

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	bool SetActorProperty(const FString& ActorID, const FString& PropertyName, const FUWPropertyValue& Value);

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	bool ConnectPrimitives(const FString& SourceID, const FString& TargetID);

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	bool ExecuteBatch(const FString& Description, const TArray<UUWCreatorCommand*>& Commands);

	// ===== Undo/Redo =====

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	bool Undo();

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	bool Redo();

	// ===== World Document =====

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	FUWWorldDocument GetWorldDocument() const;

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	FString GetWorldJson() const;

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	bool LoadWorldFromJson(const FString& JsonString);

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	bool SaveWorldToFile(const FString& FilePath);

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	bool LoadWorldFromFile(const FString& FilePath);

	// ===== Progressive Loading =====

	/** Start progressive world loading from JSON. Band 0 actors spawn immediately,
	 *  remaining actors spawn across frames via TickProgressiveLoad(). */
	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	bool BeginLoadWorldProgressive(const FString& JsonString);

	/** True while progressive loading is in progress */
	UFUNCTION(BlueprintPure, Category = "UW Creator")
	bool IsProgressiveLoadActive() const;

	/** Get the progressive loader (valid during progressive loading) */
	UFUNCTION(BlueprintPure, Category = "UW Creator")
	UUWProgressiveLoader* GetProgressiveLoader() const { return ProgressiveLoader; }

	// ===== Schema =====

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	FString GetSchema() const;

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	FString GetClassCatalog() const;

	// ===== Actor Queries =====

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	AActor* FindActorByID(const FString& ActorID) const;

	/** FName overload for internal use */
	AActor* FindActorByID(FName ActorID) const;

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	TArray<AActor*> GetAllCreatorActors() const;

	// ===== Events =====

	UPROPERTY(BlueprintAssignable, Category = "UW Creator|Events")
	FUWWorldChangedDelegate OnWorldChanged;

	// ===== Access =====

	UFUNCTION(BlueprintPure, Category = "UW Creator")
	UUWCommandHistory* GetCommandHistory() const { return CommandHistory; }

	UFUNCTION(BlueprintPure, Category = "UW Creator")
	bool IsCreatorModeActive() const { return bCreatorModeActive; }

	UFUNCTION(BlueprintCallable, Category = "UW Creator")
	void SetCreatorModeActive(bool bActive) { bCreatorModeActive = bActive; }

private:
	UPROPERTY()
	TObjectPtr<UUWCommandHistory> CommandHistory;

	/** Map of ActorID -> live actor. FName for O(1) lookups matching UUWSubsystem. */
	UPROPERTY()
	TMap<FName, TWeakObjectPtr<AActor>> ManagedActors;

	bool bCreatorModeActive = false;

	UPROPERTY()
	TObjectPtr<UUWProgressiveLoader> ProgressiveLoader;

	FTimerHandle ProgressiveLoadTimerHandle;

	void TickProgressiveLoad();
	void OnProgressiveActorSpawned(const FString& ActorID, AActor* Actor);

	/** Next auto-increment ID for unnamed actors */
	int32 NextActorIndex = 0;

	void RegisterManagedActor(FName ActorID, AActor* Actor);
	void UnregisterManagedActor(FName ActorID);
	bool ExecuteCommand(UUWCreatorCommand* Command);

	/** Generate unique ID */
	FString GenerateUniqueID(const FString& Prefix = TEXT("Actor"));
};
