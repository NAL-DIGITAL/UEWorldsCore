// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Taxonomy/UWTaxonomyTypes.h"
#include "UWAutoWrapper.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UUWAssetTaxonomy;
class UUWCreatorSubsystem;

/** Result of auto-wrapping a mesh */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWWrapResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Taxonomy")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Taxonomy")
	AActor* SpawnedActor = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Taxonomy")
	FUWClassificationResult Classification;

	UPROPERTY(BlueprintReadOnly, Category = "Taxonomy")
	FString ActorID;

	UPROPERTY(BlueprintReadOnly, Category = "Taxonomy")
	FString ErrorMessage;
};

/**
 * Auto-wraps static meshes into gameplay actors using taxonomy classification.
 * KILLER FEATURE: drop any mesh, get a fully functional actor.
 *
 * Pipeline:
 * 1. Classify mesh via UUWMeshClassifier (name + geometry + materials)
 * 2. Resolve wrapper class from classification (AUWPrimitive subclass or AStaticMeshActor fallback)
 * 3. Spawn actor, find or create StaticMeshComponent, assign mesh
 * 4. Apply tag-driven defaults: collision, physics, gameplay features
 * 5. Return FUWWrapResult with actor reference and metadata
 *
 * Note: This is a low-level utility. It spawns actors directly (not through the
 * command system). Callers (e.g., HTTP endpoints) can wrap calls in UWCreatorCommands
 * for undo/redo support.
 */
UCLASS(BlueprintType)
class UEWORLDSCORE_API UUWAutoWrapper : public UObject
{
	GENERATED_BODY()

public:
	/** Classify a mesh and spawn the appropriate gameplay actor at the given transform */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|AutoWrapper", meta = (WorldContext = "WorldContextObject"))
	static FUWWrapResult WrapMesh(const UObject* WorldContextObject, UStaticMesh* Mesh,
		FVector Location, FRotator Rotation = FRotator::ZeroRotator, FVector Scale = FVector::OneVector);

	/** Wrap a mesh using explicit tags instead of auto-classification */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|AutoWrapper", meta = (WorldContext = "WorldContextObject"))
	static FUWWrapResult WrapMeshWithTags(const UObject* WorldContextObject, UStaticMesh* Mesh,
		const FGameplayTagContainer& ForcedTags,
		FVector Location, FRotator Rotation = FRotator::ZeroRotator, FVector Scale = FVector::OneVector);

	/** Wrap multiple meshes in one call */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|AutoWrapper", meta = (WorldContext = "WorldContextObject"))
	static TArray<FUWWrapResult> BatchWrapMeshes(const UObject* WorldContextObject,
		const TArray<UStaticMesh*>& Meshes, const TArray<FTransform>& Transforms);

	/** Re-classify an existing actor's mesh and respawn with the correct wrapper class */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|AutoWrapper", meta = (WorldContext = "WorldContextObject"))
	static FUWWrapResult RewrapExistingActor(const UObject* WorldContextObject, AActor* ExistingActor);

private:
	/** Apply tag-driven property defaults from taxonomy mappings */
	static void ApplyTagDefaults(AActor* Actor, const FUWClassificationResult& Classification,
		UUWAssetTaxonomy* Taxonomy);

	/** Configure collision profile based on classification tags */
	static void ConfigureCollision(AActor* Actor, const FUWClassificationResult& Classification,
		UUWAssetTaxonomy* Taxonomy);

	/** Configure physics simulation based on classification tags */
	static void ConfigurePhysics(AActor* Actor, const FUWClassificationResult& Classification);

	/** Configure gameplay features (lights, interactions, etc.) based on classification tags */
	static void ConfigureGameplayFeatures(AActor* Actor, const FUWClassificationResult& Classification);

	/**
	 * Find or create a StaticMeshComponent on the actor.
	 * AUWPrimitive subclasses have their own mesh components (SwitchMesh, PlateMesh, etc.)
	 * so we first try FindComponentByClass. If none exists, we dynamically create one.
	 */
	static UStaticMeshComponent* FindOrCreateMeshComponent(AActor* Actor);

	/** Core wrapping logic shared by WrapMesh and WrapMeshWithTags */
	static FUWWrapResult WrapMeshInternal(const UObject* WorldContextObject, UStaticMesh* Mesh,
		const FUWClassificationResult& Classification, FVector Location, FRotator Rotation, FVector Scale);
};
