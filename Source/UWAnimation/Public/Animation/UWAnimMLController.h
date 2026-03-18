// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Animation/UWAnimationTypes.h"
#include "UWAnimMLController.generated.h"

class UUWNNEInferenceComponent;
class UUWAnimationStyleComponent;
class USkeletalMeshComponent;

/**
 * Delegate broadcast when ML inference produces new output.
 * @param Output Reference to the latest ML output float array.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMLOutputReady, const TArray<float>&, Output);

/**
 * UUWAnimMLController — orchestrates per-frame ML animation inference.
 *
 * Sits on the same actor as UUWNNEInferenceComponent (NNE model wrapper),
 * UUWAnimationStyleComponent (style conditioning), and a USkeletalMeshComponent.
 * Each tick it:
 *  1. Distance/LOD culls (skips if beyond MaxInferenceDistance or LOD=3)
 *  2. Checks inference interval (30Hz default, halved/quartered by LOD)
 *  3. Extracts current skeleton pose as a flat float vector
 *  4. Appends style conditioning from the style component
 *  5. Feeds the combined vector to the NNE inference component
 *  6. Stores the output for downstream anim nodes to read via GetMLOutput()
 *
 * Bone mapping: 22-joint humanoid skeleton. Each bone contributes 6 floats
 * (forward vector XYZ + up vector XYZ from its world-space rotation).
 * Total pose vector = 22 * 6 = 132 floats, plus 5 conditioning = 137 input features.
 */
UCLASS(ClassGroup = "UW|Animation", meta = (BlueprintSpawnableComponent))
class UWANIMATION_API UUWAnimMLController : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWAnimMLController();

	// ===== Configuration =====

	/** Base inference interval in seconds (30Hz default). Actual interval is scaled by LOD. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML", meta = (ClampMin = 0.001))
	float InferenceInterval = 0.033f;

	/** Beyond this distance from the camera, ML inference is skipped entirely. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML", meta = (ClampMin = 0.0))
	float MaxInferenceDistance = 5000.0f;

	/** LOD level: 0=full rate, 1=half rate, 2=quarter rate, 3=off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML", meta = (ClampMin = 0, ClampMax = 3))
	int32 LODLevel = 0;

	/** If true, automatically find sibling components and initialize the model in BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|ML")
	bool bAutoInitialize = true;

	// ===== Runtime State (read-only) =====

	/** Whether the controller has been successfully initialized and is running inference. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Animation|ML")
	bool bMLActive = false;

	// ===== API =====

	/**
	 * Manually initialize the controller: find sibling components, init model.
	 * Called automatically in BeginPlay if bAutoInitialize is true.
	 * @return true if all required components were found and model initialized.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|ML")
	bool Initialize();

	/** Get the latest ML inference output. Empty array if no inference has run yet. */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|ML")
	const TArray<float>& GetMLOutput() const;

	/**
	 * Extract the current skeleton pose as a flat float vector.
	 * For each mapped bone: 6 floats (forward XYZ, up XYZ).
	 * @return Flat float array of size NumMappedBones * 6.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|ML")
	TArray<float> ExtractPoseVector() const;

	/** Set LOD level at runtime (e.g., from a LOD manager). */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|ML")
	void SetLODLevel(int32 NewLODLevel);

	/** Get the number of floats per bone in the pose vector (6: fwd XYZ + up XYZ). */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|ML")
	static int32 GetFloatsPerBone() { return FloatsPerBone; }

	// ===== Events =====

	/** Broadcast when new ML output is ready. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Animation|Events")
	FOnMLOutputReady OnMLOutputReady;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Check whether inference should be skipped this frame (distance + LOD). */
	bool ShouldSkipInference() const;

	/** Get the effective inference interval accounting for LOD scaling. */
	float GetEffectiveInterval() const;

	/** Build the default bone name-to-index mapping for a 22-joint humanoid. */
	void BuildDefaultBoneMapping();

	// ----- Component references -----

	UPROPERTY()
	TObjectPtr<UUWNNEInferenceComponent> InferenceComp;

	UPROPERTY()
	TObjectPtr<UUWAnimationStyleComponent> StyleComp;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> MeshComp;

	// ----- Bone mapping -----

	/**
	 * Maps skeleton bone names to model input slot indices.
	 * Slot index determines where in the pose vector this bone's 6 floats are written.
	 */
	UPROPERTY(EditAnywhere, Category = "UW|Animation|ML", AdvancedDisplay)
	TMap<FName, int32> BoneNameToIndex;

	// ----- Internal state -----

	/** Accumulated time since last inference execution. */
	float TimeSinceLastInference = 0.0f;

	/** Cached latest ML output for fast access. */
	TArray<float> CachedMLOutput;

	/** Empty array returned when no output is available. */
	static const TArray<float> EmptyOutput;

	/** Number of floats per bone: forward XYZ (3) + up XYZ (3) = 6. */
	static constexpr int32 FloatsPerBone = 6;

	/** Number of joints in the default humanoid bone mapping. */
	static constexpr int32 DefaultJointCount = 22;
};
