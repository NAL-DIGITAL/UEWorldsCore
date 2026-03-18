// Copyright NALWorlds Team. All Rights Reserved.

#include "Animation/UWAnimationSubsystem.h"
#include "ML/UWAnimOnnxModel.h"
#include "Animation/UWMotionStyleDatabase.h"
#include "UWAnimationModule.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Animation/UWAnimMLController.h"
#include "Async/Async.h"
#include "Misc/FileHelper.h"

DECLARE_STATS_GROUP(TEXT("UWAnimation"), STATGROUP_UWAnimation, STATCAT_Advanced);
DECLARE_CYCLE_STAT(TEXT("UWAnimSubsystem Tick"), STAT_UWAnimSubsystemTick, STATGROUP_UWAnimation);

// ─────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────

UUWAnimationSubsystem::UUWAnimationSubsystem()
{
	LODDistances = { 1000.0f, 3000.0f, 5000.0f };
}

void UUWAnimationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	ModelCache.Empty();
	RegisteredActors.Empty();
	StyleDatabaseRegistry.Empty();
	DefaultStyleDatabase = nullptr;

	ActiveMLActors = 0;
	AverageInferenceTimeMs = 0.0f;
	TotalInferencesThisFrame = 0;
	InferenceTimeAccumulator = 0.0f;
	InferenceCountAccumulator = 0;
	StatsAccumulator = 0.0f;
	LODUpdateAccumulator = 0.0f;
	LODBatchIndex = 0;

	UE_LOG(LogUWAnimation, Log, TEXT("UWAnimationSubsystem initialized"));
}

void UUWAnimationSubsystem::Deinitialize()
{
	int32 ReleasedModelCount = 0;
	{
		FScopeLock Lock(&ModelCacheLock);
		ReleasedModelCount = ModelCache.Num();
		ModelCache.Empty();
	}

	RegisteredActors.Empty();
	StyleDatabaseRegistry.Empty();
	DefaultStyleDatabase = nullptr;

	UE_LOG(LogUWAnimation, Log, TEXT("UWAnimationSubsystem deinitialized — released %d cached models"), ReleasedModelCount);

	Super::Deinitialize();
}

bool UUWAnimationSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	if (!World)
	{
		return false;
	}

	// Only create for game worlds (PIE or standalone), not editor preview or menu worlds
	const EWorldType::Type WorldType = World->WorldType;
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

// ─────────────────────────────────────────────────────────────
// Tick
// ─────────────────────────────────────────────────────────────

void UUWAnimationSubsystem::Tick(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_UWAnimSubsystemTick);

	// --- LOD update (staggered over LODUpdateInterval) ---
	LODUpdateAccumulator += DeltaTime;
	if (LODUpdateAccumulator >= LODUpdateInterval)
	{
		LODUpdateAccumulator -= LODUpdateInterval;

		// Compact dead weak pointers before processing
		RegisteredActors.RemoveAll([](const TWeakObjectPtr<AActor>& Weak) { return !Weak.IsValid(); });

		const int32 NumActors = RegisteredActors.Num();
		if (NumActors > 0)
		{
			UpdateLODBatch(0, NumActors);
		}

		ActiveMLActors = NumActors;
	}

	// --- Stats window ---
	StatsAccumulator += DeltaTime;
	if (StatsAccumulator >= StatsUpdateInterval)
	{
		StatsAccumulator -= StatsUpdateInterval;

		if (InferenceCountAccumulator > 0)
		{
			AverageInferenceTimeMs = InferenceTimeAccumulator / static_cast<float>(InferenceCountAccumulator);
		}
		else
		{
			AverageInferenceTimeMs = 0.0f;
		}

		InferenceTimeAccumulator = 0.0f;
		InferenceCountAccumulator = 0;
	}

	// Reset per-frame counter at the start of each tick
	TotalInferencesThisFrame = 0;
}

TStatId UUWAnimationSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWAnimationSubsystem, STATGROUP_UWAnimation);
}

// ─────────────────────────────────────────────────────────────
// Model Cache
// ─────────────────────────────────────────────────────────────

TSharedPtr<FUWAnimOnnxModel> UUWAnimationSubsystem::GetOrLoadModel(const FString& ModelPath, const FString& RuntimeName)
{
	if (ModelPath.IsEmpty())
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("GetOrLoadModel called with empty ModelPath"));
		return nullptr;
	}

	FScopeLock Lock(&ModelCacheLock);

	// Check cache first
	if (TSharedPtr<FUWAnimOnnxModel>* Found = ModelCache.Find(ModelPath))
	{
		UE_LOG(LogUWAnimation, Verbose, TEXT("Model cache hit: %s"), *ModelPath);
		return *Found;
	}

	// Load new model
	TSharedPtr<FUWAnimOnnxModel> NewModel = MakeShared<FUWAnimOnnxModel>();
	if (!NewModel->LoadFromFile(ModelPath, RuntimeName))
	{
		UE_LOG(LogUWAnimation, Error, TEXT("Failed to load ONNX model: %s"), *ModelPath);
		return nullptr;
	}

	ModelCache.Add(ModelPath, NewModel);
	UE_LOG(LogUWAnimation, Log, TEXT("Model cached: %s (total cached: %d)"), *ModelPath, ModelCache.Num());
	return NewModel;
}

void UUWAnimationSubsystem::PreloadModel(const FString& ModelPath, const FString& RuntimeName)
{
	if (ModelPath.IsEmpty())
	{
		return;
	}

	// Check if already cached (quick read under lock)
	{
		FScopeLock Lock(&ModelCacheLock);
		if (ModelCache.Contains(ModelPath))
		{
			return;
		}
	}

	// Capture copies for the async task
	FString PathCopy = ModelPath;
	FString RuntimeCopy = RuntimeName;
	TWeakObjectPtr<UUWAnimationSubsystem> WeakThis(this);

	// File I/O off-thread, but UObject creation (NewObject) must happen on game thread.
	// So we only load raw bytes in the background, then create the NNE model on game thread.
	Async(EAsyncExecution::TaskGraph, [WeakThis, PathCopy, RuntimeCopy]()
	{
		// Step 1: Load raw ONNX bytes off-thread (safe — no UObject operations)
		TArray64<uint8> FileData;
		const bool bFileLoaded = FFileHelper::LoadFileToArray(FileData, *PathCopy);

		// Step 2: Back to game thread for NNE model creation (requires NewObject)
		AsyncTask(ENamedThreads::GameThread, [WeakThis, PathCopy, RuntimeCopy, FileData = MoveTemp(FileData), bFileLoaded]()
		{
			UUWAnimationSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}

			if (!bFileLoaded)
			{
				UE_LOG(LogUWAnimation, Warning, TEXT("Async preload failed to read file: %s"), *PathCopy);
				return;
			}

			// Create model on game thread (NewObject is safe here)
			TSharedPtr<FUWAnimOnnxModel> NewModel = MakeShared<FUWAnimOnnxModel>();
			if (!NewModel->LoadFromFileData(FileData, PathCopy, RuntimeCopy))
			{
				UE_LOG(LogUWAnimation, Warning, TEXT("Async preload failed to create model: %s"), *PathCopy);
				return;
			}

			FScopeLock Lock(&Self->ModelCacheLock);
			if (!Self->ModelCache.Contains(PathCopy))
			{
				Self->ModelCache.Add(PathCopy, NewModel);
				UE_LOG(LogUWAnimation, Log, TEXT("Model preloaded: %s (total cached: %d)"), *PathCopy, Self->ModelCache.Num());
			}
		});
	});
}

void UUWAnimationSubsystem::ReleaseModel(const FString& ModelPath)
{
	FScopeLock Lock(&ModelCacheLock);

	TSharedPtr<FUWAnimOnnxModel>* Found = ModelCache.Find(ModelPath);
	if (!Found)
	{
		UE_LOG(LogUWAnimation, Verbose, TEXT("ReleaseModel: '%s' not in cache"), *ModelPath);
		return;
	}

	// Only remove from cache. The model is destroyed when all external shared pointers
	// also release their references (shared_ptr reference counting).
	const int32 RefCount = Found->GetSharedReferenceCount();
	ModelCache.Remove(ModelPath);

	UE_LOG(LogUWAnimation, Log, TEXT("Model released from cache: %s (external refs: %d, total cached: %d)"),
		*ModelPath, RefCount - 1, ModelCache.Num());
}

int32 UUWAnimationSubsystem::GetLoadedModelCount() const
{
	FScopeLock Lock(&ModelCacheLock);
	return ModelCache.Num();
}

// ─────────────────────────────────────────────────────────────
// LOD Management
// ─────────────────────────────────────────────────────────────

void UUWAnimationSubsystem::RegisterAnimatedActor(AActor* Actor)
{
	if (!IsValid(Actor))
	{
		return;
	}

	// Avoid duplicates
	for (const TWeakObjectPtr<AActor>& Existing : RegisteredActors)
	{
		if (Existing.Get() == Actor)
		{
			return;
		}
	}

	RegisteredActors.Add(Actor);
	UE_LOG(LogUWAnimation, Verbose, TEXT("Registered animated actor: %s (total: %d)"),
		*Actor->GetName(), RegisteredActors.Num());
}

void UUWAnimationSubsystem::UnregisterAnimatedActor(AActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	const int32 Removed = RegisteredActors.RemoveAll(
		[Actor](const TWeakObjectPtr<AActor>& Weak) { return Weak.Get() == Actor; });

	if (Removed > 0)
	{
		UE_LOG(LogUWAnimation, Verbose, TEXT("Unregistered animated actor: %s (total: %d)"),
			*Actor->GetName(), RegisteredActors.Num());
	}
}

int32 UUWAnimationSubsystem::ComputeLODLevel(const AActor* Actor) const
{
	if (!IsValid(Actor))
	{
		return 3;
	}

	const FVector CameraLocation = GetPrimaryCameraLocation();
	const float DistSq = FVector::DistSquared(Actor->GetActorLocation(), CameraLocation);

	// Walk thresholds from nearest to farthest
	for (int32 LOD = 0; LOD < LODDistances.Num(); ++LOD)
	{
		const float ThresholdSq = LODDistances[LOD] * LODDistances[LOD];
		if (DistSq < ThresholdSq)
		{
			return LOD;
		}
	}

	// Beyond all thresholds
	return LODDistances.Num();
}

FVector UUWAnimationSubsystem::GetPrimaryCameraLocation() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return FVector::ZeroVector;
	}

	// Try to get the first local player's camera
	const APlayerController* PC = World->GetFirstPlayerController();
	if (PC && PC->PlayerCameraManager)
	{
		return PC->PlayerCameraManager->GetCameraLocation();
	}

	// Fallback: first player controller view location
	if (PC)
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
		return ViewLocation;
	}

	return FVector::ZeroVector;
}

void UUWAnimationSubsystem::UpdateLODBatch(int32 StartIndex, int32 EndIndex)
{
	const FVector CameraLocation = GetPrimaryCameraLocation();

	for (int32 i = StartIndex; i < EndIndex; ++i)
	{
		if (!RegisteredActors.IsValidIndex(i))
		{
			break;
		}

		AActor* Actor = RegisteredActors[i].Get();
		if (!IsValid(Actor))
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(Actor->GetActorLocation(), CameraLocation);

		int32 NewLOD = LODDistances.Num(); // Default: beyond all thresholds
		for (int32 LOD = 0; LOD < LODDistances.Num(); ++LOD)
		{
			const float ThresholdSq = LODDistances[LOD] * LODDistances[LOD];
			if (DistSq < ThresholdSq)
			{
				NewLOD = LOD;
				break;
			}
		}

		// Apply computed LOD to the actor's ML controller
		if (UUWAnimMLController* MLController = Actor->FindComponentByClass<UUWAnimMLController>())
		{
			MLController->SetLODLevel(NewLOD);
		}
	}
}

// ─────────────────────────────────────────────────────────────
// Style Database Registry
// ─────────────────────────────────────────────────────────────

void UUWAnimationSubsystem::RegisterStyleDatabase(UUWMotionStyleDatabase* Database, FGameplayTag ContextTag)
{
	if (!Database)
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("RegisterStyleDatabase called with null database"));
		return;
	}

	if (!ContextTag.IsValid())
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("RegisterStyleDatabase called with invalid context tag — setting as default"));
		DefaultStyleDatabase = Database;
		return;
	}

	StyleDatabaseRegistry.Add(ContextTag, Database);
	UE_LOG(LogUWAnimation, Log, TEXT("Registered style database for context: %s"), *ContextTag.ToString());
}

UUWMotionStyleDatabase* UUWAnimationSubsystem::GetStyleDatabase(FGameplayTag ContextTag) const
{
	if (ContextTag.IsValid())
	{
		if (const TObjectPtr<UUWMotionStyleDatabase>* Found = StyleDatabaseRegistry.Find(ContextTag))
		{
			if (*Found)
			{
				return *Found;
			}
		}
	}

	return DefaultStyleDatabase;
}

// ─────────────────────────────────────────────────────────────
// Statistics
// ─────────────────────────────────────────────────────────────

void UUWAnimationSubsystem::ReportInference(float TimeMs)
{
	TotalInferencesThisFrame++;
	InferenceTimeAccumulator += TimeMs;
	InferenceCountAccumulator++;
}
