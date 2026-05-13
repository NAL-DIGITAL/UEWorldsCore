// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWCrowdSelectionComponent.generated.h"

class APlayerController;
class UCanvas;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWCrowdSelectionChangedDelegate, const TArray<AActor*>&, Selection);

/**
 * UWCrowdSelectionComponent — Player-side RTS box-select driver.
 *
 * Attached to a PlayerController. The owning controller is responsible for
 * binding mouse-button presses to StartSelection / UpdateSelection /
 * EndSelection, and routing its HUD's Receive_DrawHUD to DrawSelectionBox.
 *
 * Selection algorithm:
 *   1. StartSelection captures the screen-space anchor point.
 *   2. UpdateSelection records the current screen-space mouse point.
 *   3. DrawSelectionBox renders a translucent quad spanning the two points.
 *   4. EndSelection projects each corner to world-space, builds an AABB, and
 *      asks UUWCrowdSubsystem::GetCrowdActorsInBox for candidates.
 *
 * The component sets bSelected=true on every match (and broadcasts
 * OnSelectionChanged). Modifier-key handling (Ctrl=add, Shift=subtract) is
 * exposed via SetSelectionMode().
 */
UENUM(BlueprintType)
enum class EUWSelectionMode : uint8
{
	Replace UMETA(DisplayName = "Replace"),
	Add     UMETA(DisplayName = "Add"),
	Toggle  UMETA(DisplayName = "Toggle"),
	Remove  UMETA(DisplayName = "Remove"),
};

UCLASS(ClassGroup = (UW), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWCrowdSelectionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWCrowdSelectionComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ===== Selection lifecycle =====

	/** Begin a drag-rectangle selection at the given screen position. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Selection")
	void StartSelection(FVector2D ScreenPos);

	/** Update the live screen position. Called every frame while dragging. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Selection")
	void UpdateSelection(FVector2D ScreenPos);

	/** Commit the selection — projects, queries the crowd subsystem, mutates state. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Selection")
	void EndSelection();

	/** Cancel an in-progress drag without selecting. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Selection")
	void CancelSelection();

	// ===== HUD draw =====

	/**
	 * Render the selection rectangle. Call from AHUD::DrawHUD passing the
	 * HUD's Canvas. No-op if no drag is active.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Selection|HUD")
	void DrawSelectionBox(UCanvas* Canvas) const;

	// ===== Queries =====

	UFUNCTION(BlueprintPure, Category = "UW|Crowd|Selection")
	TArray<AActor*> GetSelectedActors() const { return CurrentSelection; }

	UFUNCTION(BlueprintPure, Category = "UW|Crowd|Selection")
	bool IsDragging() const { return bDragging; }

	UFUNCTION(BlueprintPure, Category = "UW|Crowd|Selection")
	FVector2D GetDragStart() const { return DragStart; }

	UFUNCTION(BlueprintPure, Category = "UW|Crowd|Selection")
	FVector2D GetDragCurrent() const { return DragCurrent; }

	// ===== Mode =====

	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Selection")
	void SetSelectionMode(EUWSelectionMode InMode) { SelectionMode = InMode; }

	// ===== Delegates =====

	UPROPERTY(BlueprintAssignable, Category = "UW|Crowd|Selection|Events")
	FUWCrowdSelectionChangedDelegate OnSelectionChanged;

	// ===== Tunables =====

	/** Color of the drag quad. Alpha ~0.25 recommended. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Crowd|Selection|HUD")
	FLinearColor BoxFillColor = FLinearColor(0.2f, 0.7f, 1.f, 0.25f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Crowd|Selection|HUD")
	FLinearColor BoxBorderColor = FLinearColor(0.5f, 0.9f, 1.f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Crowd|Selection|HUD",
	          meta = (ClampMin = "0.5"))
	float BorderThickness = 2.f;

	/** Drags smaller than this many pixels do a click-pick instead of a box select. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Crowd|Selection",
	          meta = (ClampMin = "0.0"))
	float ClickPickThreshold = 4.f;

	/** Vertical world extent used when projecting the screen rectangle to 3D. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Crowd|Selection")
	float ProjectionWorldHeight = 5000.f;

protected:
	UPROPERTY(BlueprintReadOnly, Category = "UW|Crowd|Selection")
	bool bDragging = false;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Crowd|Selection")
	FVector2D DragStart = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Crowd|Selection")
	FVector2D DragCurrent = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Crowd|Selection")
	TArray<AActor*> CurrentSelection;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Crowd|Selection")
	EUWSelectionMode SelectionMode = EUWSelectionMode::Replace;

	/** Convenience accessor for the owning PlayerController. */
	APlayerController* GetOwningPC() const;

	/** Project the four corners of the drag rect to world space and build an AABB. */
	FBox ProjectScreenRectToWorld() const;

	/** Resolve a single actor at ScreenPos via a deprojected line trace pick. */
	AActor* PickActorUnderScreenPoint(FVector2D ScreenPos) const;

	/** Apply the new candidate list using current SelectionMode + modifier state. */
	void ApplySelection(const TArray<AActor*>& Candidates);

	/** Clear bSelected on every previously-selected actor and empty CurrentSelection. */
	void ClearSelectionInternal();
};
