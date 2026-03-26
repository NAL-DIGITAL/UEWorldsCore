// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWPropertySecurity.h"
#include "GameFramework/Actor.h"
#include "Components/ActorComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWPropertySecurity, Log, All);

// ---------------------------------------------------------------------------
// Denylist — property names that must NEVER be writable via scripting/HTTP
// ---------------------------------------------------------------------------

const TSet<FName>& FUWPropertySecurity::GetDeniedPropertyNames()
{
	static const TSet<FName> Denied = {
		// Replication / networking
		FName(TEXT("bReplicates")),
		FName(TEXT("bAlwaysRelevant")),
		FName(TEXT("NetDormancy")),
		FName(TEXT("NetUpdateFrequency")),
		FName(TEXT("MinNetUpdateFrequency")),
		FName(TEXT("NetCullDistanceSquared")),
		FName(TEXT("NetPriority")),
		FName(TEXT("bNetLoadOnClient")),
		FName(TEXT("bOnlyRelevantToOwner")),
		FName(TEXT("bReplicateMovement")),

		// Ownership / authority
		FName(TEXT("Role")),
		FName(TEXT("RemoteRole")),
		FName(TEXT("Owner")),
		FName(TEXT("Instigator")),
		FName(TEXT("OwningPlayerId")),
		FName(TEXT("AuthorityPlayerId")),

		// Lua sandbox flags
		FName(TEXT("bAllowIO")),
		FName(TEXT("bAllowOS")),
		FName(TEXT("bAllowDebug")),

		// Signal internals (prevent rewiring via property set — use connect API instead)
		FName(TEXT("ConnectedPrimitives")),

		// Lifecycle
		FName(TEXT("bActorIsBeingDestroyed")),
		FName(TEXT("bCanBeDamaged")),
		FName(TEXT("bAutoDestroyWhenFinished")),

		// Ticking
		FName(TEXT("PrimaryActorTick")),
		FName(TEXT("PrimaryComponentTick")),

		// Hidden state
		FName(TEXT("bHidden")),
		FName(TEXT("bIsEditorOnlyActor")),
	};
	return Denied;
}

// ---------------------------------------------------------------------------
// Owner class validation
// ---------------------------------------------------------------------------

bool FUWPropertySecurity::IsOwnerAllowedForScripting(const UObject* OwnerObject)
{
	if (!OwnerObject)
	{
		return false;
	}

	// Resolve the actor: if OwnerObject is a component, get its owning actor
	const AActor* OwnerActor = Cast<AActor>(OwnerObject);
	if (!OwnerActor)
	{
		if (const UActorComponent* Comp = Cast<UActorComponent>(OwnerObject))
		{
			OwnerActor = Comp->GetOwner();
		}
	}

	if (!OwnerActor)
	{
		return false;
	}

	// The actor (or its parent class) must be from a UW module.
	// We check this by looking for "UW" prefix in the class hierarchy.
	// AUWPrimitive is resolved at runtime to avoid hard include dependency on UWPrimitive.h
	// which might create circular module dependencies. Instead we check the class name prefix.
	for (const UClass* TestClass = OwnerActor->GetClass(); TestClass != nullptr; TestClass = TestClass->GetSuperClass())
	{
		const FString ClassName = TestClass->GetName();
		if (ClassName.StartsWith(TEXT("UW")))
		{
			return true;
		}
		// Stop at AActor — don't need to walk further up
		if (TestClass == AActor::StaticClass())
		{
			break;
		}
	}

	return false;
}

// ---------------------------------------------------------------------------
// Main filter
// ---------------------------------------------------------------------------

bool FUWPropertySecurity::IsPropertyWritable(
	const FProperty* Property,
	const UObject* OwnerObject,
	bool bCallerHasAuthority,
	FString& OutReason)
{
	if (!Property)
	{
		OutReason = TEXT("Property is null");
		return false;
	}

	const FName PropName = Property->GetFName();

	// 1. Explicit denylist — always blocked
	if (GetDeniedPropertyNames().Contains(PropName))
	{
		OutReason = FString::Printf(TEXT("Property '%s' is on the security denylist"), *PropName.ToString());
		UE_LOG(LogUWPropertySecurity, Warning, TEXT("BLOCKED: %s"), *OutReason);
		return false;
	}

	// 2. Owner must be a UW-managed class
	if (!IsOwnerAllowedForScripting(OwnerObject))
	{
		OutReason = FString::Printf(TEXT("Property '%s' — owner class '%s' is not a UW-managed actor"),
			*PropName.ToString(),
			OwnerObject ? *OwnerObject->GetClass()->GetName() : TEXT("null"));
		UE_LOG(LogUWPropertySecurity, Warning, TEXT("BLOCKED: %s"), *OutReason);
		return false;
	}

	// 3. Must have CPF_Edit (EditAnywhere / EditInstanceOnly / EditDefaultsOnly)
	if (!Property->HasAnyPropertyFlags(CPF_Edit))
	{
		OutReason = FString::Printf(TEXT("Property '%s' is not editable (missing CPF_Edit)"), *PropName.ToString());
		UE_LOG(LogUWPropertySecurity, Warning, TEXT("BLOCKED: %s"), *OutReason);
		return false;
	}

	// 4. Must NOT have CPF_DisableEditOnInstance
	if (Property->HasAnyPropertyFlags(CPF_DisableEditOnInstance))
	{
		OutReason = FString::Printf(TEXT("Property '%s' is disabled for instance editing"), *PropName.ToString());
		UE_LOG(LogUWPropertySecurity, Warning, TEXT("BLOCKED: %s"), *OutReason);
		return false;
	}

	// 5. Must NOT be private or protected native access
	if (Property->HasAnyPropertyFlags(CPF_NativeAccessSpecifierPrivate | CPF_NativeAccessSpecifierProtected))
	{
		OutReason = FString::Printf(TEXT("Property '%s' has private/protected native access"), *PropName.ToString());
		UE_LOG(LogUWPropertySecurity, Warning, TEXT("BLOCKED: %s"), *OutReason);
		return false;
	}

	// 6. Replicated properties (CPF_Net) — only writable if the caller has authority
	if (Property->HasAnyPropertyFlags(CPF_Net) && !bCallerHasAuthority)
	{
		OutReason = FString::Printf(TEXT("Property '%s' is replicated (CPF_Net) and caller lacks authority"), *PropName.ToString());
		UE_LOG(LogUWPropertySecurity, Warning, TEXT("BLOCKED: %s"), *OutReason);
		return false;
	}

	return true;
}
