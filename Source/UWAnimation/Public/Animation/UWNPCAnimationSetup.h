// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Animation/UWAnimationTypes.h"
#include "UWNPCAnimationSetup.generated.h"

class UUWAnimationStyleComponent;
class UUWAnimMLController;
class UUWNNEInferenceComponent;
class UUWFacialAnimComponent;
class UUWInteractionAnimComponent;
class UUWMotionStyleComponent;
class UUWInteractionAnimData;
class UUWMotionStyleDatabase;
class UUWAnimationStyleData;

/**
 * UUWNPCAnimationSetup — one-stop setup for NPC animation systems.
 *
 * Drop this component on any AUWNPCCharacter (or any character with
 * personality/emotion components) to automatically create and wire:
 *
 *   - UUWAnimationStyleComponent  (personality → style params)
 *   - UUWNNEInferenceComponent    (ONNX inference for body animation)
 *   - UUWAnimMLController         (orchestrates ML inference per-frame)
 *   - UUWMotionStyleComponent     (personality → MM database selection)
 *   - UUWFacialAnimComponent      (ONNX facial animation — optional)
 *   - UUWInteractionAnimComponent (affordance-tag interactions — optional)
 *
 * Configuration is exposed here; child components inherit from these settings.
 * All child components are created as subobjects in the constructor, so they
 * appear in the editor details panel for fine-tuning.
 *
 * This avoids circular dependency between UWAI and UWAnimation modules.
 */
UCLASS(ClassGroup = "UW|Animation", meta = (BlueprintSpawnableComponent, DisplayName = "NPC Animation Setup"))
class UWANIMATION_API UUWNPCAnimationSetup : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWNPCAnimationSetup();

	// ===== Configuration =====

	/** ML body model configuration (ONNX path, runtime, joints) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Setup")
	FUWMLModelConfig BodyModelConfig;

	/** Style rules data asset */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Setup")
	TObjectPtr<UUWAnimationStyleData> StyleData;

	/** Motion Matching style database */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Setup")
	TObjectPtr<UUWMotionStyleDatabase> MotionStyleDB;

	/** Interaction animation data asset */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Setup")
	TObjectPtr<UUWInteractionAnimData> InteractionData;

	/** Enable ML body animation (requires ONNX model) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Setup")
	bool bEnableMLBody = false;

	/** Enable facial animation (requires separate ONNX model) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Setup")
	bool bEnableFacial = false;

	/** Facial model config (only used if bEnableFacial) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Setup", meta = (EditCondition = "bEnableFacial"))
	FUWMLModelConfig FacialModelConfig;

	/** Enable interaction animations */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Setup")
	bool bEnableInteractions = true;

	// ===== Component Accessors =====

	UFUNCTION(BlueprintPure, Category = "UW|Animation|Setup")
	UUWAnimationStyleComponent* GetStyleComponent() const { return StyleComp; }

	UFUNCTION(BlueprintPure, Category = "UW|Animation|Setup")
	UUWAnimMLController* GetMLController() const { return MLController; }

	UFUNCTION(BlueprintPure, Category = "UW|Animation|Setup")
	UUWNNEInferenceComponent* GetBodyInference() const { return BodyInferenceComp; }

	UFUNCTION(BlueprintPure, Category = "UW|Animation|Setup")
	UUWFacialAnimComponent* GetFacialComponent() const { return FacialComp; }

	UFUNCTION(BlueprintPure, Category = "UW|Animation|Setup")
	UUWInteractionAnimComponent* GetInteractionComponent() const { return InteractionComp; }

	UFUNCTION(BlueprintPure, Category = "UW|Animation|Setup")
	UUWMotionStyleComponent* GetMotionStyleComponent() const { return MotionStyleComp; }

protected:
	virtual void BeginPlay() override;

private:
	/** Apply configuration from this setup to child components */
	void ApplyConfiguration();

	// Child components (created in constructor as subobjects)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Animation|Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UUWAnimationStyleComponent> StyleComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Animation|Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UUWNNEInferenceComponent> BodyInferenceComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Animation|Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UUWAnimMLController> MLController;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Animation|Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UUWMotionStyleComponent> MotionStyleComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Animation|Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UUWFacialAnimComponent> FacialComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Animation|Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UUWInteractionAnimComponent> InteractionComp;
};
