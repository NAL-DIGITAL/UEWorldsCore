// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWGraphMemoryBridge.generated.h"

struct FUWEpisode;
struct FUWOpinion;
class FJsonObject;

/**
 * UUWGraphMemoryBridge — Async HTTP client to nalservices graph-service.
 *
 * Provides Layer 3 (long-term) memory by persisting episodes and opinions
 * to the external graph knowledge base. All operations are fire-and-forget
 * with optional callbacks.
 *
 * API contract (graph-service):
 *   POST /api/v1/graph/{namespace}/nodes      — save episode/opinion
 *   GET  /api/v1/graph/{namespace}/nodes      — query by labels+tags
 *   POST /api/v1/graph/{namespace}/relationships — link episodes
 *   GET  /api/v1/graph/{namespace}/context    — assembled context for LLM
 *
 * Namespace: npc:{world_id}:{npc_id}
 *
 * Graceful degradation: if graph is unavailable, NPC works on Tier 0-2 alone.
 * Graph enriches but never blocks.
 */
UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWGraphMemoryBridge : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWGraphMemoryBridge();

	/** Graph service base URL. Empty = disabled (no graph calls). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Graph")
	FString GraphServiceURL;

	/** NPC namespace: npc:{world_id}:{npc_id} */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI|Graph")
	FString Namespace;

	/** Initialize with NPC identity. Must be called before any graph operations. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Graph")
	void Initialize(const FString& WorldId, const FString& NpcId);

	/** Async: save episode to graph. Fire-and-forget. */
	void SaveEpisode(const FUWEpisode& Episode);

	/** Async: save opinion to graph. Fire-and-forget. */
	void SaveOpinion(const FString& TargetId, const FUWOpinion& Opinion);

	/** Async: query context from graph. Callback with assembled context string. */
	void QueryContext(const FString& Query,
		TFunction<void(const FString& Context)> OnComplete);

	/** Is graph service reachable? */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Graph")
	bool IsGraphAvailable() const { return bGraphAvailable; }

	/** Sync interval in seconds. Periodically pushes local state to graph. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Graph",
		meta = (ClampMin = 5.0))
	float SyncInterval = 30.0f;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	bool bGraphAvailable = false;
	float SyncTimer = 0.0f;
	float HealthCheckTimer = 0.0f;

	/** Send async HTTP request. */
	void SendRequest(const FString& Verb, const FString& Path,
		TSharedPtr<FJsonObject> Body = nullptr,
		TFunction<void(bool bSuccess, TSharedPtr<FJsonObject> Response)> OnDone = nullptr);

	/** Periodic sync: push episodic + opinion state. */
	void PerformSync();

	/** Health check on graph service. */
	void CheckGraphHealth();
};
