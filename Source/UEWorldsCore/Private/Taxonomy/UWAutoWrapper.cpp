// Copyright NALWorlds Team. All Rights Reserved.

#include "Taxonomy/UWAutoWrapper.h"
#include "Taxonomy/UWMeshClassifier.h"
#include "Taxonomy/UWAssetTaxonomy.h"
#include "Taxonomy/UWTaxonomyTags.h"
#include "Primitives/UWPrimitive.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

// ============================================================================
// UUWAutoWrapper — FindOrCreateMeshComponent
// ============================================================================

UStaticMeshComponent* UUWAutoWrapper::FindOrCreateMeshComponent(AActor* Actor)
{
	if (!Actor)
	{
		return nullptr;
	}

	// 1. Try to find an existing StaticMeshComponent.
	//    AUWPrimitive subclasses define their own (SwitchMesh, PlateMesh, etc.)
	UStaticMeshComponent* MeshComp = Actor->FindComponentByClass<UStaticMeshComponent>();
	if (MeshComp)
	{
		return MeshComp;
	}

	// 2. None found — create one dynamically and attach to root
	MeshComp = NewObject<UStaticMeshComponent>(Actor, TEXT("AutoWrappedMesh"));
	if (Actor->GetRootComponent())
	{
		MeshComp->SetupAttachment(Actor->GetRootComponent());
	}
	else
	{
		// No root component — make this the root
		Actor->SetRootComponent(MeshComp);
	}
	MeshComp->RegisterComponent();

	return MeshComp;
}

// ============================================================================
// UUWAutoWrapper — WrapMesh
// ============================================================================

FUWWrapResult UUWAutoWrapper::WrapMesh(const UObject* WorldContextObject, UStaticMesh* Mesh,
	FVector Location, FRotator Rotation, FVector Scale)
{
	FUWWrapResult Result;

	if (!Mesh)
	{
		Result.ErrorMessage = TEXT("Mesh is null");
		return Result;
	}

	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	if (!World)
	{
		Result.ErrorMessage = TEXT("Invalid WorldContextObject — could not resolve UWorld");
		return Result;
	}

	UGameInstance* GameInstance = World->GetGameInstance();
	if (!GameInstance)
	{
		Result.ErrorMessage = TEXT("No GameInstance available");
		return Result;
	}

	UUWAssetTaxonomy* Taxonomy = GameInstance->GetSubsystem<UUWAssetTaxonomy>();
	if (!Taxonomy)
	{
		Result.ErrorMessage = TEXT("UUWAssetTaxonomy subsystem not found");
		return Result;
	}

	// Classify the mesh through the full pipeline
	FUWClassificationResult Classification = UUWMeshClassifier::ClassifyMesh(Mesh, Taxonomy);

	return WrapMeshInternal(WorldContextObject, Mesh, Classification, Location, Rotation, Scale);
}

// ============================================================================
// UUWAutoWrapper — WrapMeshWithTags
// ============================================================================

FUWWrapResult UUWAutoWrapper::WrapMeshWithTags(const UObject* WorldContextObject, UStaticMesh* Mesh,
	const FGameplayTagContainer& ForcedTags,
	FVector Location, FRotator Rotation, FVector Scale)
{
	FUWWrapResult Result;

	if (!Mesh)
	{
		Result.ErrorMessage = TEXT("Mesh is null");
		return Result;
	}

	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	if (!World)
	{
		Result.ErrorMessage = TEXT("Invalid WorldContextObject — could not resolve UWorld");
		return Result;
	}

	UGameInstance* GameInstance = World->GetGameInstance();
	if (!GameInstance)
	{
		Result.ErrorMessage = TEXT("No GameInstance available");
		return Result;
	}

	UUWAssetTaxonomy* Taxonomy = GameInstance->GetSubsystem<UUWAssetTaxonomy>();

	// Build a classification result from forced tags
	FUWClassificationResult Classification;
	Classification.Tags = ForcedTags;
	Classification.Confidence = 1.0f; // Forced tags are fully confident
	Classification.MatchedPatterns.Add(TEXT("ForcedTags"));

	// Extract primary category: first tag under UW.Taxonomy.Category.*
	const FGameplayTag CategoryParent = FGameplayTag::RequestGameplayTag(
		FName(TEXT("UW.Taxonomy.Category")), false);
	if (CategoryParent.IsValid())
	{
		FGameplayTagContainer CategoryTags = ForcedTags.Filter(
			FGameplayTagContainer(CategoryParent));
		if (CategoryTags.Num() > 0)
		{
			// Use the first category tag as primary
			for (const FGameplayTag& Tag : CategoryTags)
			{
				Classification.PrimaryCategory = Tag;
				break;
			}
		}
	}

	// Extract size tag
	const FGameplayTag SizeParent = FGameplayTag::RequestGameplayTag(
		FName(TEXT("UW.Taxonomy.Size")), false);
	if (SizeParent.IsValid())
	{
		FGameplayTagContainer SizeTags = ForcedTags.Filter(
			FGameplayTagContainer(SizeParent));
		for (const FGameplayTag& Tag : SizeTags)
		{
			Classification.SizeTag = Tag;
			break;
		}
	}

	// Resolve wrapper class from taxonomy mappings
	if (Taxonomy)
	{
		for (const FGameplayTag& Tag : ForcedTags)
		{
			const FUWTagPropertyMapping* Mapping = Taxonomy->FindMappingForTag(Tag);
			if (Mapping && Mapping->WrapperClass.IsValid())
			{
				Classification.RecommendedWrapperClass = Mapping->WrapperClass;
				break;
			}
		}
	}

	return WrapMeshInternal(WorldContextObject, Mesh, Classification, Location, Rotation, Scale);
}

// ============================================================================
// UUWAutoWrapper — WrapMeshInternal
// ============================================================================

FUWWrapResult UUWAutoWrapper::WrapMeshInternal(const UObject* WorldContextObject, UStaticMesh* Mesh,
	const FUWClassificationResult& Classification, FVector Location, FRotator Rotation, FVector Scale)
{
	FUWWrapResult Result;
	Result.Classification = Classification;

	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	if (!World || !Mesh)
	{
		Result.ErrorMessage = TEXT("Invalid world or mesh");
		return Result;
	}

	// --- Resolve wrapper class ---
	UClass* WrapperClass = nullptr;
	if (Classification.RecommendedWrapperClass.IsValid())
	{
		WrapperClass = Classification.RecommendedWrapperClass.TryLoadClass<AActor>();
	}
	if (!WrapperClass)
	{
		// Fallback: plain AStaticMeshActor for unclassified meshes
		WrapperClass = AStaticMeshActor::StaticClass();
	}

	// --- Spawn actor (deferred so we can configure before BeginPlay) ---
	FTransform SpawnTransform(Rotation.Quaternion(), Location, Scale);

	AActor* Actor = World->SpawnActorDeferred<AActor>(WrapperClass, SpawnTransform,
		nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Actor)
	{
		Result.ErrorMessage = FString::Printf(TEXT("Failed to spawn actor of class %s"), *WrapperClass->GetName());
		return Result;
	}

	// --- Set mesh via FindOrCreateMeshComponent ---
	UStaticMeshComponent* MeshComp = FindOrCreateMeshComponent(Actor);
	if (MeshComp)
	{
		MeshComp->SetStaticMesh(Mesh);
	}

	// --- Apply tags to UWPrimitive if applicable ---
	if (AUWPrimitive* Primitive = Cast<AUWPrimitive>(Actor))
	{
		Primitive->PrimitiveTags.AppendTags(Classification.Tags);

		// Set a display name from the mesh name
		Primitive->DisplayName = FText::FromString(Mesh->GetName());
	}

	// --- Finish spawning (triggers BeginPlay) ---
	Actor->FinishSpawning(SpawnTransform);

	// --- Post-spawn configuration (after BeginPlay so components are initialized) ---
	UGameInstance* GameInstance = World->GetGameInstance();
	UUWAssetTaxonomy* Taxonomy = GameInstance ? GameInstance->GetSubsystem<UUWAssetTaxonomy>() : nullptr;

	if (Taxonomy)
	{
		ApplyTagDefaults(Actor, Classification, Taxonomy);
		ConfigureCollision(Actor, Classification, Taxonomy);
	}
	ConfigurePhysics(Actor, Classification);
	ConfigureGameplayFeatures(Actor, Classification);

	// --- Generate a unique ID for tracking ---
	Result.ActorID = FString::Printf(TEXT("Wrap_%s_%u"), *Mesh->GetName(), Actor->GetUniqueID());
#if WITH_EDITOR
	Actor->SetActorLabel(Result.ActorID);
#endif

	Result.bSuccess = true;
	Result.SpawnedActor = Actor;

	UE_LOG(LogTemp, Log, TEXT("UWAutoWrapper: Wrapped '%s' → %s (class=%s, confidence=%.2f, tags=%d)"),
		*Mesh->GetName(), *Result.ActorID, *WrapperClass->GetName(),
		Classification.Confidence, Classification.Tags.Num());

	return Result;
}

// ============================================================================
// UUWAutoWrapper — BatchWrapMeshes
// ============================================================================

TArray<FUWWrapResult> UUWAutoWrapper::BatchWrapMeshes(const UObject* WorldContextObject,
	const TArray<UStaticMesh*>& Meshes, const TArray<FTransform>& Transforms)
{
	TArray<FUWWrapResult> Results;
	Results.Reserve(Meshes.Num());

	const int32 Count = Meshes.Num();
	for (int32 i = 0; i < Count; ++i)
	{
		if (!Meshes[i])
		{
			FUWWrapResult FailResult;
			FailResult.ErrorMessage = FString::Printf(TEXT("Mesh at index %d is null"), i);
			Results.Add(FailResult);
			continue;
		}

		// Use provided transform or identity
		FTransform Transform = Transforms.IsValidIndex(i) ? Transforms[i] : FTransform::Identity;

		FUWWrapResult WrapResult = WrapMesh(WorldContextObject, Meshes[i],
			Transform.GetLocation(), Transform.GetRotation().Rotator(), Transform.GetScale3D());
		Results.Add(MoveTemp(WrapResult));
	}

	return Results;
}

// ============================================================================
// UUWAutoWrapper — RewrapExistingActor
// ============================================================================

FUWWrapResult UUWAutoWrapper::RewrapExistingActor(const UObject* WorldContextObject, AActor* ExistingActor)
{
	FUWWrapResult Result;

	if (!ExistingActor)
	{
		Result.ErrorMessage = TEXT("ExistingActor is null");
		return Result;
	}

	// Extract mesh from the existing actor
	UStaticMeshComponent* MeshComp = ExistingActor->FindComponentByClass<UStaticMeshComponent>();
	if (!MeshComp || !MeshComp->GetStaticMesh())
	{
		Result.ErrorMessage = TEXT("ExistingActor has no StaticMeshComponent with a valid mesh");
		return Result;
	}

	UStaticMesh* Mesh = MeshComp->GetStaticMesh();
	const FTransform Transform = ExistingActor->GetActorTransform();

	// Destroy the old actor
	ExistingActor->Destroy();

	// Rewrap with the extracted mesh and transform
	return WrapMesh(WorldContextObject, Mesh,
		Transform.GetLocation(), Transform.GetRotation().Rotator(), Transform.GetScale3D());
}

// ============================================================================
// UUWAutoWrapper — ApplyTagDefaults
// ============================================================================

void UUWAutoWrapper::ApplyTagDefaults(AActor* Actor, const FUWClassificationResult& Classification,
	UUWAssetTaxonomy* Taxonomy)
{
	if (!Actor || !Taxonomy)
	{
		return;
	}

	for (const FGameplayTag& Tag : Classification.Tags)
	{
		const FUWTagPropertyMapping* Mapping = Taxonomy->FindMappingForTag(Tag);
		if (!Mapping)
		{
			continue;
		}

		// Apply default properties via FProperty reflection
		UClass* ActorClass = Actor->GetClass();
		for (const auto& Pair : Mapping->DefaultProperties)
		{
			FProperty* Property = ActorClass->FindPropertyByName(FName(*Pair.Key));
			if (!Property)
			{
				continue;
			}

			void* ValuePtr = Property->ContainerPtrToValuePtr<void>(Actor);
			if (ValuePtr)
			{
				Property->ImportText_Direct(*Pair.Value, ValuePtr, Actor, PPF_None);
			}
		}
	}
}

// ============================================================================
// UUWAutoWrapper — ConfigureCollision
// ============================================================================

void UUWAutoWrapper::ConfigureCollision(AActor* Actor, const FUWClassificationResult& Classification,
	UUWAssetTaxonomy* Taxonomy)
{
	if (!Actor)
	{
		return;
	}

	UStaticMeshComponent* MeshComp = Actor->FindComponentByClass<UStaticMeshComponent>();
	if (!MeshComp)
	{
		return;
	}

	// Check for explicit collision profile from tag mappings
	if (Taxonomy)
	{
		for (const FGameplayTag& Tag : Classification.Tags)
		{
			const FUWTagPropertyMapping* Mapping = Taxonomy->FindMappingForTag(Tag);
			if (Mapping && Mapping->CollisionProfile != NAME_None)
			{
				MeshComp->SetCollisionProfileName(Mapping->CollisionProfile);
				return; // First explicit profile wins
			}
		}
	}

	// Tag-driven collision defaults
	if (Classification.Tags.HasTag(UWTags::Taxonomy_Function_Blocking.GetTag()))
	{
		MeshComp->SetCollisionProfileName(TEXT("BlockAll"));
		MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	else if (Classification.Tags.HasTag(UWTags::Taxonomy_Function_Decoration.GetTag()))
	{
		MeshComp->SetCollisionProfileName(TEXT("OverlapAll"));
		MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
	else
	{
		// Default: standard blocking collision for most objects
		MeshComp->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
}

// ============================================================================
// UUWAutoWrapper — ConfigurePhysics
// ============================================================================

void UUWAutoWrapper::ConfigurePhysics(AActor* Actor, const FUWClassificationResult& Classification)
{
	if (!Actor)
	{
		return;
	}

	UStaticMeshComponent* MeshComp = Actor->FindComponentByClass<UStaticMeshComponent>();
	if (!MeshComp)
	{
		return;
	}

	if (Classification.Tags.HasTag(UWTags::Taxonomy_Function_Physics.GetTag()))
	{
		MeshComp->SetSimulatePhysics(true);
		MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		MeshComp->SetMobility(EComponentMobility::Movable);
	}
	else if (Classification.Tags.HasTag(UWTags::Taxonomy_Function_Pickup.GetTag()))
	{
		MeshComp->SetSimulatePhysics(true);
		MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		MeshComp->SetMobility(EComponentMobility::Movable);

		// Pickup items get lighter mass for easier interaction
		MeshComp->SetMassOverrideInKg(NAME_None, 5.0f, true);
	}
}

// ============================================================================
// UUWAutoWrapper — ConfigureGameplayFeatures
// ============================================================================

void UUWAutoWrapper::ConfigureGameplayFeatures(AActor* Actor, const FUWClassificationResult& Classification)
{
	if (!Actor)
	{
		return;
	}

	// LightSource: attach a point light component
	if (Classification.Tags.HasTag(UWTags::Taxonomy_Function_LightSource.GetTag()))
	{
		UPointLightComponent* Light = Actor->FindComponentByClass<UPointLightComponent>();
		if (!Light)
		{
			Light = NewObject<UPointLightComponent>(Actor, TEXT("AutoWrappedLight"));
			if (Actor->GetRootComponent())
			{
				Light->SetupAttachment(Actor->GetRootComponent());
			}
			Light->RegisterComponent();
		}

		// Warm light defaults for torches/lanterns/candles
		Light->SetIntensity(5000.0f);
		Light->SetAttenuationRadius(500.0f);
		Light->SetLightColor(FLinearColor(1.0f, 0.85f, 0.6f)); // Warm amber

		// Adjust light position: place slightly above the mesh center
		UStaticMeshComponent* MeshComp = Actor->FindComponentByClass<UStaticMeshComponent>();
		if (MeshComp && MeshComp->GetStaticMesh())
		{
			const FBox MeshBounds = MeshComp->GetStaticMesh()->GetBoundingBox();
			const float MeshHeight = MeshBounds.GetSize().Z;
			Light->SetRelativeLocation(FVector(0.0f, 0.0f, MeshHeight * 0.8f));
		}
	}

	// Interactable: log setup hint (actual interaction setup is game-specific via UWInteraction)
	if (Classification.Tags.HasTag(UWTags::Taxonomy_Function_Interactable.GetTag()))
	{
		UE_LOG(LogTemp, Verbose, TEXT("UWAutoWrapper: Actor '%s' tagged as Interactable — "
			"consider adding UWInteraction component for full interaction support"),
			*Actor->GetName());
	}

	// Destructible: log setup hint (actual destructible mesh conversion is engine-specific)
	if (Classification.Tags.HasTag(UWTags::Taxonomy_Function_Destructible.GetTag()))
	{
		UE_LOG(LogTemp, Verbose, TEXT("UWAutoWrapper: Actor '%s' tagged as Destructible — "
			"consider converting to GeometryCollection for Chaos Destruction"),
			*Actor->GetName());
	}
}
