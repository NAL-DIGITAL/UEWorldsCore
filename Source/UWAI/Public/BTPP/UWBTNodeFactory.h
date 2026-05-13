// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Templates/SubclassOf.h"
#include "BTPP/UWBTPPTypes.h"
#include "UWBTNodeFactory.generated.h"

class UUWBTNode;

/**
 * Singleton-style registry that maps short class names (used in XML / data
 * assets) to concrete UUWBTNode subclasses, and instantiates them.
 *
 * Built-in classes are registered lazily on first Get() call:
 *   "Sequence", "Fallback", "ReactiveSequence", "Parallel",
 *   "Inverter", "Repeater", "Timeout", "Cooldown", "BBCondition",
 *   "MoveTo", "PlayAnim", "SetBB", "Wait", "Log".
 *
 * Game code can register new entries at any time via RegisterNodeClass.
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTNodeFactory : public UObject
{
	GENERATED_BODY()

public:
	/** Accessor for the process-wide singleton. */
	UFUNCTION(BlueprintCallable, Category = "BTPP|Factory")
	static UUWBTNodeFactory* Get();

	/**
	 * Register / override a node class under ClassKey.
	 * Class lookup is case-sensitive against ClassKey (FName).
	 */
	UFUNCTION(BlueprintCallable, Category = "BTPP|Factory")
	void RegisterNodeClass(FName ClassKey, TSubclassOf<UUWBTNode> NodeClass);

	/** Returns the registered class for ClassKey, or nullptr if missing. */
	UFUNCTION(BlueprintCallable, Category = "BTPP|Factory")
	TSubclassOf<UUWBTNode> FindClass(FName ClassKey) const;

	/**
	 * Instantiates one node from Config (applies SetConfig, builds children recursively).
	 * Returns nullptr on lookup failure for the root class.
	 */
	UFUNCTION(BlueprintCallable, Category = "BTPP|Factory")
	UUWBTNode* CreateNode(const FUWBTNodeConfig& Config, UObject* Outer);

	/** Returns every registered class key — useful for tooling. */
	UFUNCTION(BlueprintCallable, Category = "BTPP|Factory")
	TArray<FName> GetRegisteredKeys() const;

private:
	void EnsureBuiltInsRegistered();

	UPROPERTY()
	TMap<FName, TSubclassOf<UUWBTNode>> Registry;

	bool bBuiltInsRegistered = false;

	static UUWBTNodeFactory* Singleton;
};
