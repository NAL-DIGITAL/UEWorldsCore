// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BTPP/UWBTPPTypes.h"
#include "UWBTTreeComponent.generated.h"

class UUWBTTreeAsset;
class UUWBTNode;
class UUWBTBlackboard;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWBTTreeCompleted, EUWBTNodeStatus, FinalStatus);

/**
 * Drives a single behavior-tree instance on its owning actor.
 *
 * Lifecycle:
 *    SetTreeAsset(Asset) → instantiates root + blackboard (no ticking).
 *    StartTree()          → enables ticking.
 *    Each TickComponent   → Root->Tick(); when Root returns Success/Failure,
 *                            OnTreeCompleted fires. Auto-restarts if bAutoRestart.
 *    StopTree()           → halts + clears root.
 *    PauseTree()/ResumeTree() — soft pause; component stays ticking but root is skipped.
 */
UCLASS(ClassGroup = (UWAI), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWBTTreeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWBTTreeComponent();

	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree")
	void SetTreeAsset(UUWBTTreeAsset* InAsset);

	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree")
	UUWBTTreeAsset* GetTreeAsset() const { return TreeAsset; }

	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree")
	UUWBTBlackboard* GetBlackboard() const { return Blackboard; }

	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree")
	UUWBTNode* GetRoot() const { return Root; }

	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree")
	void AddBlackboardEntry(FName Key, const FString& Value);

	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree")
	void StartTree();

	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree")
	void StopTree();

	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree")
	void PauseTree();

	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree")
	void ResumeTree();

	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree")
	bool IsRunning() const { return bRunning && !bPaused; }

	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree")
	int32 GetCompletedCycles() const { return CompletedCycles; }

	/** Fired whenever Root returns Success or Failure (i.e. completes one cycle). */
	UPROPERTY(BlueprintAssignable, Category = "BTPP|Tree")
	FUWBTTreeCompleted OnTreeCompleted;

	/** If true, after each Root completion the tree is re-armed and restarted next tick. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Tree")
	bool bAutoRestart = true;

	/** If true, StartTree is invoked from BeginPlay (after SetTreeAsset). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Tree")
	bool bAutoStart = true;

	/** Tree asset to load on BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Tree")
	TObjectPtr<UUWBTTreeAsset> TreeAsset;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void InstantiateTree();
	void DestroyTreeInstance();

	UPROPERTY(Transient)
	TObjectPtr<UUWBTNode> Root;

	UPROPERTY(Transient)
	TObjectPtr<UUWBTBlackboard> Blackboard;

	UPROPERTY(Transient)
	bool bRunning = false;

	UPROPERTY(Transient)
	bool bPaused = false;

	UPROPERTY(Transient)
	int32 CompletedCycles = 0;
};
