// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWAnimationDebugComponent.generated.h"

class UUWAnimationStyleComponent;
class UUWAnimMLController;
class UUWNNEInferenceComponent;
class USkeletalMeshComponent;

/**
 * UUWAnimationDebugComponent — draws debug visualization for animation systems.
 *
 * When attached to an actor alongside animation components, it renders:
 *  - Style parameter bars (Energy, Openness, Tension, Irregularity, Weight)
 *  - ML inference status (active/inactive, LOD, latency, async state)
 *  - Bone mapping overlay (green = has ML data, red = missing)
 *  - Body region mask (upper/lower body tinted differently)
 *
 * In shipping builds all drawing is compiled out — the component becomes a no-op.
 */
UCLASS(ClassGroup = "UW|Animation", meta = (BlueprintSpawnableComponent))
class UWANIMATION_API UUWAnimationDebugComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWAnimationDebugComponent();

	// ===== Configuration =====

	/** Show style parameter bars above the actor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Debug")
	bool bShowStyleParams = true;

	/** Show ML inference status text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Debug")
	bool bShowMLStatus = true;

	/** Show bone mapping overlay (lines from each mapped bone) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Debug")
	bool bShowBoneMappings = false;

	/** Show body region mask (upper/lower body bones tinted) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Debug")
	bool bShowRegionMask = false;

	/** Scale factor for debug text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Debug", meta = (ClampMin = 0.1, ClampMax = 5.0))
	float DebugTextScale = 1.0f;

	/** Color for debug text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Debug")
	FColor TextColor = FColor::White;

	/** Vertical offset above actor for debug text (in world units) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Debug", meta = (ClampMin = 0.0))
	float VerticalOffset = 100.0f;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
#if !UE_BUILD_SHIPPING
	/** Cache sibling component references (called once, stores as weak pointers) */
	void CacheSiblingComponents();

	/** Draw style parameter bars above the actor */
	void DrawStyleParams(const FVector& BaseLocation) const;

	/** Draw ML inference status text */
	void DrawMLStatus(const FVector& BaseLocation) const;

	/** Draw bone mapping overlay lines */
	void DrawBoneMappings() const;

	/** Draw body region mask (upper/lower body bones) */
	void DrawRegionMask() const;

	/** Helper: draw a single horizontal bar in world space */
	void DrawParamBar(const FVector& Origin, float Value, const FColor& BarColor, const FString& Label) const;

	// ----- Cached component references (weak pointers) -----

	TWeakObjectPtr<UUWAnimationStyleComponent> CachedStyleComp;
	TWeakObjectPtr<UUWAnimMLController> CachedMLController;
	TWeakObjectPtr<UUWNNEInferenceComponent> CachedInferenceComp;
	TWeakObjectPtr<USkeletalMeshComponent> CachedMeshComp;

	bool bComponentsCached = false;

	// ----- Upper body bone names (for region mask) -----

	static const TSet<FName>& GetUpperBodyBones();
#endif // !UE_BUILD_SHIPPING
};
