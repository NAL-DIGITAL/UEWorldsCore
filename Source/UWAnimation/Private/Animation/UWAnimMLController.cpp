// Copyright NALWorlds Team. All Rights Reserved.

#include "Animation/UWAnimMLController.h"
#include "ML/UWNNEInferenceComponent.h"
#include "Animation/UWAnimationStyleComponent.h"
#include "UWAnimationModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

const TArray<float> UUWAnimMLController::EmptyOutput = {};

// ===== Default 22-joint humanoid bone names =====
// Order matches typical UE Mannequin / ALS skeleton.
static const FName GDefaultBoneNames[] =
{
	FName(TEXT("pelvis")),        // 0
	FName(TEXT("spine_01")),      // 1
	FName(TEXT("spine_02")),      // 2
	FName(TEXT("spine_03")),      // 3
	FName(TEXT("neck_01")),       // 4
	FName(TEXT("head")),          // 5
	FName(TEXT("clavicle_l")),    // 6
	FName(TEXT("clavicle_r")),    // 7
	FName(TEXT("upperarm_l")),    // 8
	FName(TEXT("upperarm_r")),    // 9
	FName(TEXT("lowerarm_l")),    // 10
	FName(TEXT("lowerarm_r")),    // 11
	FName(TEXT("hand_l")),        // 12
	FName(TEXT("hand_r")),        // 13
	FName(TEXT("thigh_l")),       // 14
	FName(TEXT("thigh_r")),       // 15
	FName(TEXT("calf_l")),        // 16
	FName(TEXT("calf_r")),        // 17
	FName(TEXT("foot_l")),        // 18
	FName(TEXT("foot_r")),        // 19
	FName(TEXT("ik_foot_l")),     // 20
	FName(TEXT("ik_foot_r")),     // 21
};

static constexpr int32 GDefaultBoneCount = UE_ARRAY_COUNT(GDefaultBoneNames);

// =============================================================================

UUWAnimMLController::UUWAnimMLController()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.0f; // We manage our own interval
	SetIsReplicatedByDefault(false);
}

// =============================================================================
// Lifecycle
// =============================================================================

void UUWAnimMLController::BeginPlay()
{
	Super::BeginPlay();

	if (bAutoInitialize)
	{
		if (!Initialize())
		{
			UE_LOG(LogUWAnimation, Warning,
				TEXT("%s: UWAnimMLController auto-init failed — ML inference disabled."),
				*GetOwner()->GetName());
		}
	}
}

void UUWAnimMLController::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bMLActive)
	{
		return;
	}

	// Step 1: LOD / distance culling
	if (ShouldSkipInference())
	{
		return;
	}

	// Step 2: Check interval
	TimeSinceLastInference += DeltaTime;
	const float EffectiveInterval = GetEffectiveInterval();
	if (TimeSinceLastInference < EffectiveInterval)
	{
		return;
	}
	TimeSinceLastInference = 0.0f;

	// Step 3: Build input vector [current_pose_flat, style_conditioning_5floats]
	TArray<float> PoseVector = ExtractPoseVector();
	if (PoseVector.Num() == 0)
	{
		UE_LOG(LogUWAnimation, VeryVerbose, TEXT("%s: Empty pose vector — skipping inference."),
			*GetOwner()->GetName());
		return;
	}

	// Append style conditioning (5 floats: energy, openness, tension, irregularity, weight)
	TArray<float> Conditioning;
	if (StyleComp)
	{
		Conditioning = StyleComp->GetMLConditioningVector();
	}
	else
	{
		// Default neutral conditioning if no style component
		Conditioning = { 0.5f, 0.5f, 0.5f, 0.2f, 0.5f };
	}

	TArray<float> InputVector;
	InputVector.Reserve(PoseVector.Num() + Conditioning.Num());
	InputVector.Append(PoseVector);
	InputVector.Append(Conditioning);

	// Step 4: Feed to inference component
	InferenceComp->SetInputData(InputVector);
	if (!InferenceComp->RunInference())
	{
		UE_LOG(LogUWAnimation, VeryVerbose, TEXT("%s: RunInference returned false (in-flight or failed)."),
			*GetOwner()->GetName());
		return;
	}

	// Step 5: Store output for downstream consumers
	const TArray<float>& Output = InferenceComp->GetOutputData();
	if (Output.Num() > 0)
	{
		CachedMLOutput = Output;
		OnMLOutputReady.Broadcast(CachedMLOutput);
	}
}

// =============================================================================
// Public API
// =============================================================================

bool UUWAnimMLController::Initialize()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		UE_LOG(LogUWAnimation, Error, TEXT("UWAnimMLController::Initialize — no owning actor."));
		return false;
	}

	// Find sibling components
	InferenceComp = Owner->FindComponentByClass<UUWNNEInferenceComponent>();
	StyleComp = Owner->FindComponentByClass<UUWAnimationStyleComponent>();
	MeshComp = Owner->FindComponentByClass<USkeletalMeshComponent>();

	if (!InferenceComp)
	{
		UE_LOG(LogUWAnimation, Error,
			TEXT("%s: UWAnimMLController requires UUWNNEInferenceComponent on the same actor."),
			*Owner->GetName());
		return false;
	}

	if (!MeshComp)
	{
		UE_LOG(LogUWAnimation, Error,
			TEXT("%s: UWAnimMLController requires USkeletalMeshComponent on the same actor."),
			*Owner->GetName());
		return false;
	}

	if (!StyleComp)
	{
		UE_LOG(LogUWAnimation, Warning,
			TEXT("%s: UWAnimMLController — no UUWAnimationStyleComponent found. Using default conditioning."),
			*Owner->GetName());
	}

	// Build default bone mapping if none was configured in the editor
	if (BoneNameToIndex.Num() == 0)
	{
		BuildDefaultBoneMapping();
	}

	// Initialize the inference model if it's not already ready
	if (!InferenceComp->IsModelReady())
	{
		if (!InferenceComp->InitializeModel())
		{
			UE_LOG(LogUWAnimation, Error,
				TEXT("%s: UWAnimMLController — failed to initialize NNE model."),
				*Owner->GetName());
			return false;
		}
	}

	bMLActive = true;
	TimeSinceLastInference = 0.0f;
	CachedMLOutput.Empty();

	UE_LOG(LogUWAnimation, Log,
		TEXT("%s: UWAnimMLController initialized — %d bones mapped, LOD %d, interval %.1fms."),
		*Owner->GetName(), BoneNameToIndex.Num(), LODLevel, InferenceInterval * 1000.0f);

	return true;
}

const TArray<float>& UUWAnimMLController::GetMLOutput() const
{
	if (CachedMLOutput.Num() > 0)
	{
		return CachedMLOutput;
	}
	return EmptyOutput;
}

TArray<float> UUWAnimMLController::ExtractPoseVector() const
{
	if (!MeshComp || BoneNameToIndex.Num() == 0)
	{
		return {};
	}

	const int32 NumMappedBones = BoneNameToIndex.Num();
	TArray<float> PoseVector;
	PoseVector.SetNumZeroed(NumMappedBones * FloatsPerBone);

	for (const auto& Pair : BoneNameToIndex)
	{
		const FName& BoneName = Pair.Key;
		const int32 SlotIndex = Pair.Value;

		if (SlotIndex < 0 || SlotIndex >= NumMappedBones)
		{
			continue;
		}

		const int32 BoneIndex = MeshComp->GetBoneIndex(BoneName);
		if (BoneIndex == INDEX_NONE)
		{
			// Bone not found in this skeleton — leave zeroed
			continue;
		}

		// Use component-space (root-relative) transform — ML models expect
		// root-relative rotations, not world-space (which changes with actor movement)
		const FTransform WorldBoneTransform = MeshComp->GetBoneTransform(BoneIndex);
		const FTransform BoneTransform = WorldBoneTransform.GetRelativeTransform(MeshComp->GetComponentTransform());
		const FQuat BoneQuat = BoneTransform.GetRotation();

		// Extract forward (X) and up (Z) direction vectors from the bone rotation
		const FVector Forward = BoneQuat.GetForwardVector();
		const FVector Up = BoneQuat.GetUpVector();

		const int32 BaseIdx = SlotIndex * FloatsPerBone;
		PoseVector[BaseIdx + 0] = static_cast<float>(Forward.X);
		PoseVector[BaseIdx + 1] = static_cast<float>(Forward.Y);
		PoseVector[BaseIdx + 2] = static_cast<float>(Forward.Z);
		PoseVector[BaseIdx + 3] = static_cast<float>(Up.X);
		PoseVector[BaseIdx + 4] = static_cast<float>(Up.Y);
		PoseVector[BaseIdx + 5] = static_cast<float>(Up.Z);
	}

	return PoseVector;
}

void UUWAnimMLController::SetLODLevel(int32 NewLODLevel)
{
	LODLevel = FMath::Clamp(NewLODLevel, 0, 3);

	if (LODLevel == 3)
	{
		UE_LOG(LogUWAnimation, Verbose, TEXT("%s: ML inference disabled (LOD 3)."),
			GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"));
	}
}

// =============================================================================
// Internal
// =============================================================================

bool UUWAnimMLController::ShouldSkipInference() const
{
	// LOD 3 = completely off
	if (LODLevel >= 3)
	{
		return true;
	}

	// Distance culling: check distance to local player camera
	const UWorld* World = GetWorld();
	if (!World)
	{
		return true;
	}

	const APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		// No local player — likely dedicated server, skip ML entirely
		return true;
	}

	FVector CameraLocation;
	FRotator CameraRotation;
	PC->GetPlayerViewPoint(CameraLocation, CameraRotation);

	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return true;
	}

	const float DistanceSq = FVector::DistSquared(Owner->GetActorLocation(), CameraLocation);
	const float MaxDistSq = MaxInferenceDistance * MaxInferenceDistance;

	return DistanceSq > MaxDistSq;
}

float UUWAnimMLController::GetEffectiveInterval() const
{
	// LOD 0 = 1x, LOD 1 = 2x, LOD 2 = 4x
	const float LODMultiplier = static_cast<float>(1 << FMath::Clamp(LODLevel, 0, 2));
	return InferenceInterval * LODMultiplier;
}

void UUWAnimMLController::BuildDefaultBoneMapping()
{
	static_assert(GDefaultBoneCount == 22, "Default bone list must have exactly 22 entries.");

	BoneNameToIndex.Empty(GDefaultBoneCount);
	for (int32 i = 0; i < GDefaultBoneCount; ++i)
	{
		BoneNameToIndex.Add(GDefaultBoneNames[i], i);
	}

	UE_LOG(LogUWAnimation, Verbose, TEXT("Built default 22-joint bone mapping."));
}
