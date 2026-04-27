// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "UObject/Interface.h"
#include "IUWModuleSaveable.generated.h"

/**
 * Module-level save interface.
 *
 * Subsystems (UGameInstanceSubsystem, UWorldSubsystem, etc.) implement this
 * interface so each module contributes its own save data without the core
 * UWSaveTypes.h needing to know about every domain struct.
 *
 * The save subsystem discovers all implementors via GetGameInstance()->GetSubsystemArray()
 * and calls WriteSaveData / ReadSaveData during save/load.
 *
 * NOTE: This is separate from the actor-level IUWSaveable in Interfaces/UWSaveable.h,
 * which handles per-actor serialization.  This interface is for module/subsystem-level
 * bulk state (inventory subsystem, quest subsystem, economy subsystem, etc.).
 */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UUWModuleSaveable : public UInterface
{
	GENERATED_BODY()
};

class UEWORLDSCORE_API IUWModuleSaveable
{
	GENERATED_BODY()

public:
	/**
	 * Unique key identifying this module's save contribution.
	 * Examples: "Inventory", "Quest", "Economy", "AI"
	 * Must be stable across versions — changing it breaks existing saves.
	 */
	virtual FName GetSaveKey() const = 0;

	/**
	 * Serialize this module's current state into a byte buffer.
	 * Called by UWSaveSubsystem::CollectModuleSaveData() before writing to disk.
	 *
	 * @param Ar  Memory writer to serialize into. Use standard UE serialization (Ar << Value).
	 */
	virtual void WriteSaveData(FMemoryWriter& Ar) = 0;

	/**
	 * Restore this module's state from a previously serialized byte buffer.
	 * Called by UWSaveSubsystem::RestoreModuleSaveData() after loading from disk.
	 *
	 * @param Ar  Memory reader to deserialize from. Use standard UE serialization (Ar << Value).
	 */
	virtual void ReadSaveData(FMemoryReader& Ar) = 0;
};
