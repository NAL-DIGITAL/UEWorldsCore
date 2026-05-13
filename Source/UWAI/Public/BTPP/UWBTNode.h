// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "BTPP/UWBTPPTypes.h"
#include "UWBTNode.generated.h"

class UUWBTBlackboard;
class UUWBTTreeComponent;

/**
 * Base class for every behavior-tree node.
 *
 * Subclass either in C++ or Blueprint. Override ExecuteTick (BlueprintNativeEvent),
 * not Tick() directly — Tick() does book-keeping and dispatches to ExecuteTick.
 *
 * Lifecycle per activation:
 *    Tick(...) repeatedly  →  returns Idle (no-op) / Running / Success / Failure.
 *    OnHalt() called once when the owning composite or tree aborts the node.
 */
UCLASS(Blueprintable, BlueprintType, EditInlineNew, Abstract)
class UWAI_API UUWBTNode : public UObject
{
	GENERATED_BODY()

public:
	UUWBTNode();

	/**
	 * Drive a single tick. Wraps ExecuteTick with start-of-activation
	 * book-keeping and OnTreeNodeStarted broadcasts.
	 *
	 * @param DeltaTime   Frame delta from the tree component.
	 * @param Blackboard  Shared blackboard for this tree instance.
	 * @return New status; node decides whether to be re-ticked next frame.
	 */
	virtual EUWBTNodeStatus Tick(float DeltaTime, UUWBTBlackboard* Blackboard);

	/** Aborts the node; recursively halts running children. */
	UFUNCTION(BlueprintCallable, Category = "BTPP|Node")
	virtual void OnHalt();

	/** Push static configuration (params + child specs) onto this node. */
	virtual void SetConfig(const FUWBTNodeConfig& Config);

	/** Helpers for subclasses. */
	UFUNCTION(BlueprintCallable, Category = "BTPP|Node")
	bool GetParam(FName Key, FString& OutValue) const;

	UFUNCTION(BlueprintCallable, Category = "BTPP|Node")
	float GetParamFloat(FName Key, float Default = 0.f) const;

	UFUNCTION(BlueprintCallable, Category = "BTPP|Node")
	int32 GetParamInt(FName Key, int32 Default = 0) const;

	UFUNCTION(BlueprintCallable, Category = "BTPP|Node")
	bool GetParamBool(FName Key, bool Default = false) const;

	UFUNCTION(BlueprintCallable, Category = "BTPP|Node")
	FName GetParamName(FName Key, FName Default = NAME_None) const;

	/** Last status as observed by the tree (Idle unless ticked). */
	UFUNCTION(BlueprintCallable, Category = "BTPP|Node")
	EUWBTNodeStatus GetLastStatus() const { return LastStatus; }

	UFUNCTION(BlueprintCallable, Category = "BTPP|Node")
	FName GetNodeID() const { return NodeID; }

	UFUNCTION(BlueprintCallable, Category = "BTPP|Node")
	FName GetNodeClass() const { return NodeClass; }

	const TArray<TObjectPtr<UUWBTNode>>& GetChildren() const { return Children; }

	void SetOwningTree(UUWBTTreeComponent* InOwner);

	UUWBTTreeComponent* GetOwningTree() const { return OwningTree.Get(); }

protected:
	/**
	 * Per-class tick logic. Default implementation returns Success.
	 * Subclasses override to provide meaningful behavior.
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "BTPP|Node", DisplayName = "Execute Tick")
	EUWBTNodeStatus ExecuteTick(float DeltaTime, UUWBTBlackboard* Blackboard);
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard);

	/** Called the frame this node transitions from Idle to a non-idle state. */
	UFUNCTION(BlueprintNativeEvent, Category = "BTPP|Node", DisplayName = "On Enter")
	void OnEnter(UUWBTBlackboard* Blackboard);
	virtual void OnEnter_Implementation(UUWBTBlackboard* Blackboard) {}

	/** Called the frame this node leaves Running. */
	UFUNCTION(BlueprintNativeEvent, Category = "BTPP|Node", DisplayName = "On Exit")
	void OnExit(EUWBTNodeStatus FinalStatus, UUWBTBlackboard* Blackboard);
	virtual void OnExit_Implementation(EUWBTNodeStatus FinalStatus, UUWBTBlackboard* Blackboard) {}

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BTPP|Node")
	FName NodeID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BTPP|Node")
	FName NodeClass;

	UPROPERTY(BlueprintReadOnly, Category = "BTPP|Node")
	TArray<TObjectPtr<UUWBTNode>> Children;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BTPP|Node")
	TArray<FUWBTBlackboardEntry> Params;

protected:
	UPROPERTY(Transient)
	EUWBTNodeStatus LastStatus = EUWBTNodeStatus::Idle;

	UPROPERTY(Transient)
	TWeakObjectPtr<UUWBTTreeComponent> OwningTree;
};
