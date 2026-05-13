// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BTPP/UWBTPPTypes.h"
#include "UWBTTreeAsset.generated.h"

/**
 * Data-driven behavior tree definition.
 *
 * A tree asset stores only configuration (FUWBTNodeConfig). The tree
 * component / factory instantiates concrete UUWBTNode instances at
 * runtime — assets contain no UObject children, which keeps them
 * cheaply duplicable across AI instances.
 *
 * Two authoring routes:
 *   1) Drag-edit RootNode in the Details panel (UPROPERTY tree).
 *   2) Call FromXML(...) with a string describing the structure.
 *
 * Supported XML grammar (minimal, dependency-free):
 *     <Tree>
 *       <NodeClass id="optional" key="value" key2="..">
 *         <ChildNodeClass ... />
 *       </NodeClass>
 *     </Tree>
 * Tag name maps to FUWBTNodeConfig::NodeClass; attributes become Params.
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTTreeAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Root of the static tree definition. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Tree")
	FUWBTNodeConfig RootNode;

	/** Pre-populated blackboard entries copied into every fresh instance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Tree")
	TArray<FUWBTBlackboardEntry> InitialBlackboard;

	/** Optional human-readable description for editor / docs tooling. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Tree", meta = (MultiLine = true))
	FString Description;

	/**
	 * Parse the given XML string into RootNode (replacing any existing config).
	 *
	 * @return true if parsing produced a usable root, false otherwise.
	 *         OutError is filled with a short diagnostic on failure.
	 */
	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree")
	bool FromXML(const FString& XMLContent, FString& OutError);

	/** Convenience overload for blueprint callers that don't care about the error string. */
	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree", meta = (DisplayName = "From XML (No Error Out)"))
	bool FromXMLSimple(const FString& XMLContent);

	/** Serializes RootNode back to a normalized XML representation. */
	UFUNCTION(BlueprintCallable, Category = "BTPP|Tree")
	FString ToXML() const;

private:
	void NodeToXML(const FUWBTNodeConfig& Node, FString& Out, int32 Indent) const;
};
