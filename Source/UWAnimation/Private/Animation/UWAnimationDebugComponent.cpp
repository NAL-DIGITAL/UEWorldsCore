// Copyright NALWorlds Team. All Rights Reserved.

#include "Animation/UWAnimationDebugComponent.h"

#if !UE_BUILD_SHIPPING

#include "Animation/UWAnimationStyleComponent.h"
#include "Animation/UWAnimMLController.h"
#include "ML/UWNNEInferenceComponent.h"
#include "UWAnimationModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

// =============================================================================
// Upper body bone set for region mask visualization
// =============================================================================

const TSet<FName>& UUWAnimationDebugComponent::GetUpperBodyBones()
{
	static const TSet<FName> UpperBones =
	{
		FName(TEXT("spine_01")),
		FName(TEXT("spine_02")),
		FName(TEXT("spine_03")),
		FName(TEXT("neck_01")),
		FName(TEXT("head")),
		FName(TEXT("clavicle_l")),
		FName(TEXT("clavicle_r")),
		FName(TEXT("upperarm_l")),
		FName(TEXT("upperarm_r")),
		FName(TEXT("lowerarm_l")),
		FName(TEXT("lowerarm_r")),
		FName(TEXT("hand_l")),
		FName(TEXT("hand_r")),
	};
	return UpperBones;
}

// Default 22-joint bone names (must match UWAnimMLController)
static const FName GDebugBoneNames[] =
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

static constexpr int32 GDebugBoneCount = UE_ARRAY_COUNT(GDebugBoneNames);

// =============================================================================
// Constructor
// =============================================================================

UUWAnimationDebugComponent::UUWAnimationDebugComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.0f;
	SetIsReplicatedByDefault(false);

	// Debug component should tick after everything else
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

// =============================================================================
// Lifecycle
// =============================================================================

void UUWAnimationDebugComponent::BeginPlay()
{
	Super::BeginPlay();
	CacheSiblingComponents();
}

void UUWAnimationDebugComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Re-cache if any pointer went stale
	if (!bComponentsCached
		|| (bShowStyleParams && CachedStyleComp.IsStale())
		|| (bShowMLStatus && (CachedMLController.IsStale() || CachedInferenceComp.IsStale()))
		|| ((bShowBoneMappings || bShowRegionMask) && CachedMeshComp.IsStale()))
	{
		CacheSiblingComponents();
	}

	// Nothing to draw if all options are off
	if (!bShowStyleParams && !bShowMLStatus && !bShowBoneMappings && !bShowRegionMask)
	{
		return;
	}

	const FVector ActorLocation = Owner->GetActorLocation();
	const FVector BaseLocation = ActorLocation + FVector(0.0f, 0.0f, VerticalOffset);

	if (bShowStyleParams)
	{
		DrawStyleParams(BaseLocation);
	}

	if (bShowMLStatus)
	{
		// ML status draws below the style params
		const float MLOffset = bShowStyleParams ? -30.0f * DebugTextScale : 0.0f;
		DrawMLStatus(BaseLocation + FVector(0.0f, 0.0f, MLOffset));
	}

	if (bShowBoneMappings)
	{
		DrawBoneMappings();
	}

	if (bShowRegionMask)
	{
		DrawRegionMask();
	}
}

// =============================================================================
// Caching
// =============================================================================

void UUWAnimationDebugComponent::CacheSiblingComponents()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	CachedStyleComp = Owner->FindComponentByClass<UUWAnimationStyleComponent>();
	CachedMLController = Owner->FindComponentByClass<UUWAnimMLController>();
	CachedInferenceComp = Owner->FindComponentByClass<UUWNNEInferenceComponent>();
	CachedMeshComp = Owner->FindComponentByClass<USkeletalMeshComponent>();

	bComponentsCached = true;
}

// =============================================================================
// Style Parameter Bars
// =============================================================================

void UUWAnimationDebugComponent::DrawStyleParams(const FVector& BaseLocation) const
{
	const UUWAnimationStyleComponent* StyleComp = CachedStyleComp.Get();
	if (!StyleComp)
	{
		DrawDebugString(GetWorld(), BaseLocation, TEXT("Style: [no component]"), nullptr, FColor::Red, 0.0f, true, DebugTextScale);
		return;
	}

	const FUWAnimationStyleParams& Style = StyleComp->CurrentStyle;

	// Active style tag displayed at top
	const FString StyleTagName = Style.ActiveStyleTag.IsValid()
		? Style.ActiveStyleTag.ToString()
		: TEXT("None");
	DrawDebugString(GetWorld(), BaseLocation + FVector(0.0f, 0.0f, 20.0f * DebugTextScale),
		FString::Printf(TEXT("Style: %s"), *StyleTagName),
		nullptr, TextColor, 0.0f, true, DebugTextScale);

	// Draw 5 bars stacked vertically below the style tag
	// Each bar offset by 15 units downward
	const float BarSpacing = 15.0f * DebugTextScale;

	DrawParamBar(BaseLocation + FVector(0.0f, 0.0f, 0.0f),
		Style.Energy, FColor::Red, TEXT("Energy"));

	DrawParamBar(BaseLocation + FVector(0.0f, 0.0f, -BarSpacing),
		Style.Openness, FColor::Green, TEXT("Open"));

	DrawParamBar(BaseLocation + FVector(0.0f, 0.0f, -BarSpacing * 2.0f),
		Style.Tension, FColor::Yellow, TEXT("Tension"));

	DrawParamBar(BaseLocation + FVector(0.0f, 0.0f, -BarSpacing * 3.0f),
		Style.Irregularity, FColor::Cyan, TEXT("Irreg"));

	DrawParamBar(BaseLocation + FVector(0.0f, 0.0f, -BarSpacing * 4.0f),
		Style.Weight, FColor::Purple, TEXT("Weight"));
}

void UUWAnimationDebugComponent::DrawParamBar(const FVector& Origin, float Value, const FColor& BarColor, const FString& Label) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float BarLength = 50.0f * DebugTextScale; // Max bar length in world units
	const float FilledLength = BarLength * FMath::Clamp(Value, 0.0f, 1.0f);

	// Bar is drawn along the actor's right vector (Y axis in world space for simplicity)
	const FVector BarStart = Origin;
	const FVector BarEnd = Origin + FVector(0.0f, BarLength, 0.0f);
	const FVector FilledEnd = Origin + FVector(0.0f, FilledLength, 0.0f);

	// Background bar (dark grey)
	DrawDebugLine(World, BarStart, BarEnd, FColor(40, 40, 40), false, 0.0f, SDPG_Foreground, 2.0f);

	// Filled portion
	if (FilledLength > 0.1f)
	{
		DrawDebugLine(World, BarStart, FilledEnd, BarColor, false, 0.0f, SDPG_Foreground, 3.0f);
	}

	// Label + numeric value to the left of the bar
	const FString Text = FString::Printf(TEXT("%s %.2f"), *Label, Value);
	DrawDebugString(World, Origin + FVector(0.0f, -5.0f * DebugTextScale, 0.0f),
		Text, nullptr, BarColor, 0.0f, true, DebugTextScale * 0.75f);
}

// =============================================================================
// ML Inference Status
// =============================================================================

void UUWAnimationDebugComponent::DrawMLStatus(const FVector& BaseLocation) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const UUWAnimMLController* MLController = CachedMLController.Get();
	const UUWNNEInferenceComponent* InferenceComp = CachedInferenceComp.Get();

	if (!MLController && !InferenceComp)
	{
		DrawDebugString(World, BaseLocation, TEXT("ML: [no components]"), nullptr, FColor(128, 128, 128), 0.0f, true, DebugTextScale);
		return;
	}

	// Build status string
	FString StatusText = TEXT("ML: ");

	// Active/Inactive
	if (MLController)
	{
		StatusText += MLController->bMLActive ? TEXT("Active") : TEXT("Inactive");
		StatusText += FString::Printf(TEXT(" [LOD %d]"), MLController->LODLevel);
	}
	else
	{
		StatusText += TEXT("No Controller");
	}

	// Inference timing and async state
	if (InferenceComp)
	{
		StatusText += FString::Printf(TEXT(" [%.1fms]"), InferenceComp->LastInferenceTimeMs);

		if (InferenceComp->IsInferenceInProgress())
		{
			StatusText += TEXT(" [ASYNC IN-FLIGHT]");
		}

		StatusText += FString::Printf(TEXT(" [#%lld]"), InferenceComp->TotalInferenceCount);
	}

	// Color: green if active, red if inactive, yellow if no controller
	FColor StatusColor = FColor::Yellow;
	if (MLController)
	{
		StatusColor = MLController->bMLActive ? FColor::Green : FColor::Red;
	}

	DrawDebugString(World, BaseLocation, StatusText, nullptr, StatusColor, 0.0f, true, DebugTextScale);

	// On-screen HUD overlay with unique key per actor
	if (GEngine && GetOwner())
	{
		const uint64 ActorKey = GetOwner()->GetUniqueID();
		GEngine->AddOnScreenDebugMessage(
			static_cast<int32>(ActorKey & 0x7FFFFFFF),
			0.0f,
			StatusColor,
			FString::Printf(TEXT("[%s] %s"), *GetOwner()->GetName(), *StatusText)
		);
	}
}

// =============================================================================
// Bone Mapping Overlay
// =============================================================================

void UUWAnimationDebugComponent::DrawBoneMappings() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const USkeletalMeshComponent* MeshComp = CachedMeshComp.Get();
	if (!MeshComp)
	{
		return;
	}

	const UUWAnimMLController* MLController = CachedMLController.Get();
	const UUWNNEInferenceComponent* InferenceComp = CachedInferenceComp.Get();

	// Determine if we have ML output data available
	const bool bHasMLOutput = MLController && InferenceComp
		&& MLController->bMLActive
		&& MLController->GetMLOutput().Num() > 0;

	// Number of floats per bone in the ML output (6: fwd XYZ + up XYZ)
	const int32 FloatsPerBone = UUWAnimMLController::GetFloatsPerBone();
	const int32 MLOutputNum = bHasMLOutput ? MLController->GetMLOutput().Num() : 0;

	for (int32 i = 0; i < GDebugBoneCount; ++i)
	{
		const FName& BoneName = GDebugBoneNames[i];
		const int32 BoneIndex = MeshComp->GetBoneIndex(BoneName);

		if (BoneIndex == INDEX_NONE)
		{
			// Bone not present in this skeleton — skip
			continue;
		}

		const FVector BoneWorldPos = MeshComp->GetBoneTransform(BoneIndex).GetLocation();

		// Green if ML output covers this bone's slot, red if not
		const int32 SlotEndFloat = (i + 1) * FloatsPerBone;
		const bool bBoneHasMLData = bHasMLOutput && (SlotEndFloat <= MLOutputNum);
		const FColor BoneColor = bBoneHasMLData ? FColor::Green : FColor::Red;

		// Draw sphere at bone position
		DrawDebugSphere(World, BoneWorldPos, 3.0f, 6, BoneColor, false, 0.0f, SDPG_Foreground, 1.0f);

		// Draw line from bone upward (visual anchor)
		DrawDebugLine(World, BoneWorldPos, BoneWorldPos + FVector(0.0f, 0.0f, 8.0f),
			BoneColor, false, 0.0f, SDPG_Foreground, 0.5f);

		// Label the bone
		DrawDebugString(World, BoneWorldPos + FVector(0.0f, 0.0f, 10.0f),
			BoneName.ToString(), nullptr, BoneColor, 0.0f, true, DebugTextScale * 0.5f);
	}
}

// =============================================================================
// Body Region Mask
// =============================================================================

void UUWAnimationDebugComponent::DrawRegionMask() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const USkeletalMeshComponent* MeshComp = CachedMeshComp.Get();
	if (!MeshComp)
	{
		return;
	}

	const TSet<FName>& UpperBones = GetUpperBodyBones();

	// Colors for regions
	const FColor UpperColor = FColor(100, 180, 255); // Light blue for upper body
	const FColor LowerColor = FColor(255, 180, 100); // Orange for lower body

	for (int32 i = 0; i < GDebugBoneCount; ++i)
	{
		const FName& BoneName = GDebugBoneNames[i];
		const int32 BoneIndex = MeshComp->GetBoneIndex(BoneName);

		if (BoneIndex == INDEX_NONE)
		{
			continue;
		}

		const FVector BoneWorldPos = MeshComp->GetBoneTransform(BoneIndex).GetLocation();
		const bool bIsUpper = UpperBones.Contains(BoneName);
		const FColor& RegionColor = bIsUpper ? UpperColor : LowerColor;

		// Draw larger sphere to indicate region membership
		DrawDebugSphere(World, BoneWorldPos, 5.0f, 8, RegionColor, false, 0.0f, SDPG_Foreground, 1.5f);

		// Draw connection line to parent bone if we can find it
		const int32 ParentBoneIndex = MeshComp->GetParentBone(BoneName) != NAME_None
			? MeshComp->GetBoneIndex(MeshComp->GetParentBone(BoneName))
			: INDEX_NONE;

		if (ParentBoneIndex != INDEX_NONE)
		{
			const FVector ParentWorldPos = MeshComp->GetBoneTransform(ParentBoneIndex).GetLocation();
			DrawDebugLine(World, BoneWorldPos, ParentWorldPos, RegionColor, false, 0.0f, SDPG_Foreground, 1.0f);
		}
	}

	// Legend text at actor location
	if (const AActor* Owner = GetOwner())
	{
		const FVector LegendPos = Owner->GetActorLocation() + FVector(0.0f, 0.0f, VerticalOffset - 90.0f * DebugTextScale);
		DrawDebugString(World, LegendPos, TEXT("Upper Body"), nullptr, UpperColor, 0.0f, true, DebugTextScale * 0.6f);
		DrawDebugString(World, LegendPos + FVector(0.0f, 0.0f, -10.0f * DebugTextScale),
			TEXT("Lower Body"), nullptr, LowerColor, 0.0f, true, DebugTextScale * 0.6f);
	}
}

#else // UE_BUILD_SHIPPING

// =============================================================================
// Shipping build — no-op stubs
// =============================================================================

UUWAnimationDebugComponent::UUWAnimationDebugComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWAnimationDebugComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UUWAnimationDebugComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

#endif // !UE_BUILD_SHIPPING
