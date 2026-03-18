// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Taxonomy/UWTaxonomyTypes.h"
#include "UWRemoteVisionClassifier.generated.h"

class UStaticMesh;
class UUWAssetTaxonomy;
class UTextureRenderTarget2D;

/**
 * Configuration for vision-based mesh classification.
 * Supports local (wan2gp) and cloud backend endpoints.
 */
USTRUCT(BlueprintType)
struct UWTAXONOMY_API FUWVisionSettings
{
	GENERATED_BODY()

	/** Whether vision classification is enabled */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vision")
	bool bEnabled = false;

	/** Backend endpoint URL (local: http://localhost:8150, cloud: configured per-project) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vision")
	FString EndpointUrl = TEXT("http://localhost:8150");

	/** API path for classification */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vision")
	FString ClassifyPath = TEXT("/api/vision/classify");

	/** API path for benchmark (all models) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vision")
	FString BenchmarkPath = TEXT("/api/vision/benchmark");

	/** Vision model ID to use (florence2, molmo2-4b, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vision")
	FString ModelId = TEXT("molmo2-4b");

	/** Timeout for HTTP requests in seconds (Molmo2 can take 60-100s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vision")
	float TimeoutSeconds = 120.0f;

	/** Use JPEG compression instead of PNG for smaller network payloads.
	 *  JPEG at quality 90 is ~4x smaller with negligible quality loss for ML. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vision")
	bool bUseJPEG = true;

	/** JPEG quality (1-100). Only used when bUseJPEG is true. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vision", meta = (ClampMin = "1", ClampMax = "100"))
	int32 JPEGQuality = 90;

	/** Minimum rule-based confidence below which vision is triggered.
	 *  If rule-based classification returns >= this, vision is skipped. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vision")
	float VisionTriggerThreshold = 0.5f;

	/** Resolution for mesh thumbnail rendering (square) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vision")
	int32 ThumbnailSize = 512;

	/** Optional: cloud API key for authenticated endpoints */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vision")
	FString ApiKey;

	/** Provider type for selecting request format */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vision")
	FString Provider = TEXT("local");  // "local" (wan2gp), "cloud"
};

/** Result of vision-based classification (from external backend) */
USTRUCT(BlueprintType)
struct UWTAXONOMY_API FUWVisionClassifyResult
{
	GENERATED_BODY()

	/** Matched category tags from vision model */
	UPROPERTY(BlueprintReadOnly, Category = "Vision")
	TArray<FString> MatchedCategories;

	/** Matched material tags */
	UPROPERTY(BlueprintReadOnly, Category = "Vision")
	TArray<FString> MatchedMaterials;

	/** Matched function tags */
	UPROPERTY(BlueprintReadOnly, Category = "Vision")
	TArray<FString> MatchedFunctions;

	/** Model confidence 0-1 */
	UPROPERTY(BlueprintReadOnly, Category = "Vision")
	float Confidence = 0.0f;

	/** Free-form caption from the model */
	UPROPERTY(BlueprintReadOnly, Category = "Vision")
	FString Caption;

	/** Model ID that produced this result */
	UPROPERTY(BlueprintReadOnly, Category = "Vision")
	FString ModelId;

	/** Processing time in seconds */
	UPROPERTY(BlueprintReadOnly, Category = "Vision")
	float ProcessingTime = 0.0f;

	/** Was the request successful? */
	UPROPERTY(BlueprintReadOnly, Category = "Vision")
	bool bSuccess = false;

	/** Error message if failed */
	UPROPERTY(BlueprintReadOnly, Category = "Vision")
	FString Error;
};

/** Delegate for async vision classification completion */
DECLARE_DYNAMIC_DELEGATE_TwoParams(FOnVisionClassifyComplete, const FUWVisionClassifyResult&, Result, UStaticMesh*, Mesh);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnVisionClassifyCompleteMulti, const FUWVisionClassifyResult&, Result, UStaticMesh*, Mesh);

/**
 * Vision-based mesh classifier.
 * Sends mesh thumbnails to a local or cloud vision AI backend
 * for classification, then maps results to UW taxonomy tags.
 *
 * Supports:
 * - Local backend (wan2gp at localhost:8150)
 * - Cloud backend (configurable URL + API key)
 * - Constrained taxonomy vocabulary (categories, materials, functions)
 * - Async HTTP requests with callbacks
 * - Benchmark mode (compare multiple models)
 */
UCLASS(BlueprintType)
class UWTAXONOMY_API UUWRemoteVisionClassifier : public UObject
{
	GENERATED_BODY()

public:
	/** Current settings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vision")
	FUWVisionSettings Settings;

	/** Request async vision classification for a mesh (Blueprint delegate). */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|Vision")
	void RequestClassification(
		UStaticMesh* Mesh,
		UUWAssetTaxonomy* Taxonomy,
		const FOnVisionClassifyComplete& OnComplete);

	/** Request classification from base64 image (Blueprint delegate). */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|Vision")
	void RequestClassificationFromBase64(
		const FString& Base64Image,
		UUWAssetTaxonomy* Taxonomy,
		const FOnVisionClassifyComplete& OnComplete);

	/** C++ lambda version: classify a mesh with TFunction callback. */
	void RequestClassificationWithCallback(
		UStaticMesh* Mesh,
		UUWAssetTaxonomy* Taxonomy,
		TFunction<void(const FUWVisionClassifyResult&, UStaticMesh*)> OnComplete);

	/** C++ lambda version: classify from base64 image with TFunction callback. */
	void RequestClassificationFromBase64WithCallback(
		const FString& Base64Image,
		UUWAssetTaxonomy* Taxonomy,
		TFunction<void(const FUWVisionClassifyResult&)> OnComplete);

	/** Request benchmark across all models for a mesh */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|Vision")
	void RequestBenchmark(
		UStaticMesh* Mesh,
		UUWAssetTaxonomy* Taxonomy);

	/** Broadcast when any benchmark result arrives */
	UPROPERTY(BlueprintAssignable, Category = "Vision")
	FOnVisionClassifyCompleteMulti OnBenchmarkResult;

	/** Convert vision result to gameplay tags */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|Vision")
	static FGameplayTagContainer VisionResultToTags(const FUWVisionClassifyResult& VisionResult);

	/** Merge vision result into an existing classification result */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|Vision")
	static FUWClassificationResult MergeVisionResult(
		const FUWClassificationResult& RuleResult,
		const FUWVisionClassifyResult& VisionResult);

	/** Check if the vision backend is reachable */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|Vision")
	void CheckBackendHealth();

	/** Whether the backend was reachable on last health check */
	UPROPERTY(BlueprintReadOnly, Category = "Vision")
	bool bBackendAvailable = false;

	/** Render a mesh to a base64-encoded PNG thumbnail.
	 *  Uses UE's asset thumbnail system for fast previews. */
	UFUNCTION(BlueprintCallable, Category = "UW Taxonomy|Vision")
	FString RenderMeshThumbnail(UStaticMesh* Mesh) const;

	/** Encode a base64 image from raw pixel data (PNG format) */
	static FString EncodeImageBase64(const TArray<FColor>& Pixels, int32 Width, int32 Height);

	/** Load a PNG file and optionally re-compress to JPEG for smaller base64 payload */
	FString LoadAndEncodeImageFile(const FString& FilePath) const;

private:
	/** Build the taxonomy tag lists for the request payload */
	void BuildTaxonomyPayload(
		UUWAssetTaxonomy* Taxonomy,
		TArray<FString>& OutCategories,
		TArray<FString>& OutMaterials,
		TArray<FString>& OutFunctions) const;

	/** Send HTTP POST to the vision backend */
	void SendClassifyRequest(
		const FString& Base64Image,
		const TArray<FString>& Categories,
		const TArray<FString>& Materials,
		const TArray<FString>& Functions,
		const FString& ApiPath,
		const FString& ModelId,
		UStaticMesh* Mesh,
		TFunction<void(const FUWVisionClassifyResult&)> Callback);

	/** Parse the JSON response into FUWVisionClassifyResult */
	static FUWVisionClassifyResult ParseClassifyResponse(
		const FString& ResponseBody,
		const FString& ModelId);
};
