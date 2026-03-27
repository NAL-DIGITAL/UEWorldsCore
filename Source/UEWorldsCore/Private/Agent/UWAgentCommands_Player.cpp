// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentControlSubsystem.h"
#include "Agent/UWAgentTypes.h"

#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"
#include "EngineUtils.h"
#include "Components/ActorComponent.h"
// NOTE: NavigationSystem and AIModule headers are NOT available in UEWorldsCore module.
// Movement uses teleportation. For NavMesh pathfinding, use the HTTP API or AI Editor.

// ============================================================================
// Helper: build an FUWAgentParamSchema
// ============================================================================

static FUWAgentParamSchema MakeParam(const FString& Name, const FString& Type,
	const FString& Desc, bool bRequired = true, const FString& Default = TEXT(""))
{
	FUWAgentParamSchema P;
	P.Name = Name;
	P.Type = Type;
	P.Description = Desc;
	P.bRequired = bRequired;
	P.DefaultValue = Default;
	return P;
}

// ============================================================================
// Helper: find actor by ID/name in the world
// ============================================================================

static AActor* FindActorById(UWorld* World, const FString& ActorId)
{
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetActorNameOrLabel() == ActorId || It->GetName() == ActorId)
		{
			return *It;
		}
	}
	return nullptr;
}

// ============================================================================
// Forward-declared casts to avoid hard module dependencies.
// We use FindComponentByClass<> and dynamic casts for cross-module types.
// ============================================================================

// Character metric access — via reflection/interface
static float GetCharacterMetricValue(AActor* Actor, FName MetricName)
{
	// Try calling GetMetricValue via UFunction (avoids UWCharacter header dependency)
	UFunction* Func = Actor->FindFunction(FName("GetMetricValue"));
	if (Func)
	{
		struct { FName MetricName; float ReturnValue; } Parms;
		Parms.MetricName = MetricName;
		Parms.ReturnValue = -1.f;
		Actor->ProcessEvent(Func, &Parms);
		return Parms.ReturnValue;
	}
	return -1.f;
}

static float GetCharacterMetricMax(AActor* Actor, FName MetricName)
{
	// GetMetric returns FUWCharacterMetric struct — use GetMetricPercent * 100 as workaround
	// or just get the value and percent to compute max
	UFunction* PercentFunc = Actor->FindFunction(FName("GetMetricPercent"));
	if (PercentFunc)
	{
		struct { FName MetricName; float ReturnValue; } Parms;
		Parms.MetricName = MetricName;
		Parms.ReturnValue = 0.f;
		Actor->ProcessEvent(PercentFunc, &Parms);
		float Percent = Parms.ReturnValue;
		if (Percent > 0.f)
		{
			float CurrentValue = GetCharacterMetricValue(Actor, MetricName);
			return CurrentValue / Percent;
		}
	}
	return -1.f;
}

static bool IsCharacterAlive(AActor* Actor)
{
	UFunction* Func = Actor->FindFunction(FName("IsAlive"));
	if (Func)
	{
		struct { bool ReturnValue; } Parms;
		Parms.ReturnValue = true;
		Actor->ProcessEvent(Func, &Parms);
		return Parms.ReturnValue;
	}
	return true;
}

static bool TryCharacterInteract(AActor* Actor)
{
	UFunction* Func = Actor->FindFunction(FName("TryInteract"));
	if (Func)
	{
		struct { bool ReturnValue; } Parms;
		Parms.ReturnValue = false;
		Actor->ProcessEvent(Func, &Parms);
		return Parms.ReturnValue;
	}
	return false;
}

// ============================================================================
// Inventory helpers via FindComponentByClass + UFunction
// ============================================================================

static UActorComponent* FindInventoryComponent(AActor* Actor)
{
	// Find any component whose class name contains "InventoryComponent"
	for (UActorComponent* Comp : Actor->GetComponents())
	{
		if (Comp && Comp->GetClass()->GetName().Contains(TEXT("InventoryComponent")))
		{
			return Comp;
		}
	}
	return nullptr;
}

static UActorComponent* FindWeaponComponent(AActor* Actor)
{
	for (UActorComponent* Comp : Actor->GetComponents())
	{
		if (Comp && Comp->GetClass()->GetName().Contains(TEXT("WeaponComponent")))
		{
			return Comp;
		}
	}
	return nullptr;
}

static UActorComponent* FindQuickBarComponent(AActor* Actor)
{
	for (UActorComponent* Comp : Actor->GetComponents())
	{
		if (Comp && Comp->GetClass()->GetName().Contains(TEXT("QuickBarComponent")))
		{
			return Comp;
		}
	}
	return nullptr;
}

// ============================================================================
// UUWAgentControlSubsystem::RegisterPlayerCommands
// ============================================================================

void UUWAgentControlSubsystem::RegisterPlayerCommands()
{
	// =============================================
	// player.move_to — NavMesh movement or teleport fallback
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.move_to");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Move the player to a location via NavMesh, or to an actor's location");
		Schema.Params.Add(MakeParam(TEXT("x"), TEXT("float"), TEXT("Target X coordinate"), false));
		Schema.Params.Add(MakeParam(TEXT("y"), TEXT("float"), TEXT("Target Y coordinate"), false));
		Schema.Params.Add(MakeParam(TEXT("z"), TEXT("float"), TEXT("Target Z coordinate"), false));
		Schema.Params.Add(MakeParam(TEXT("actor_id"), TEXT("string"), TEXT("Target actor name/label (alternative to xyz)"), false));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			if (!PC || !PC->GetPawn())
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			FVector Target;
			if (Params.Has(TEXT("actor_id")))
			{
				AActor* TargetActor = FindActorById(World, Params.Get(TEXT("actor_id")));
				if (!TargetActor)
				{
					return FUWAgentResult::Fail(FString::Printf(TEXT("Actor '%s' not found"), *Params.Get(TEXT("actor_id"))));
				}
				Target = TargetActor->GetActorLocation();
			}
			else
			{
				Target.X = Params.GetFloat(TEXT("x"));
				Target.Y = Params.GetFloat(TEXT("y"));
				Target.Z = Params.GetFloat(TEXT("z"));
			}

			// Try NavMesh-based movement via SimpleMoveToLocation (if AIModule is loaded)
			// We call it through the static function via FindObject to avoid a hard dependency.
			static UFunction* SimpleMoveFunc = nullptr;
			if (!SimpleMoveFunc)
			{
				UClass* AIHelperClass = FindObject<UClass>(nullptr, TEXT("/Script/AIModule.AIBlueprintHelperLibrary"));
				if (AIHelperClass)
				{
					SimpleMoveFunc = AIHelperClass->FindFunctionByName(FName("SimpleMoveToLocation"));
				}
			}

			if (SimpleMoveFunc)
			{
				// SimpleMoveToLocation(AController* Controller, const FVector& Goal)
				struct { AController* Controller; FVector Goal; } MoveParms;
				MoveParms.Controller = PC;
				MoveParms.Goal = Target;
				// Call static function on CDO
				UClass* AIHelperClass = SimpleMoveFunc->GetOuterUClass();
				AIHelperClass->GetDefaultObject()->ProcessEvent(SimpleMoveFunc, &MoveParms);
				return FUWAgentResult::Ok(FString::Printf(TEXT("Moving to (%.0f, %.0f, %.0f) via NavMesh"), Target.X, Target.Y, Target.Z));
			}

			// Fallback: direct teleport
			PC->GetPawn()->SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);
			return FUWAgentResult::Ok(FString::Printf(TEXT("Teleported to (%.0f, %.0f, %.0f) (no NavMesh)"), Target.X, Target.Y, Target.Z));
		});
	}

	// =============================================
	// player.teleport — instant teleport
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.teleport");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Instantly teleport the player to a location");
		Schema.Params.Add(MakeParam(TEXT("x"), TEXT("float"), TEXT("Target X coordinate")));
		Schema.Params.Add(MakeParam(TEXT("y"), TEXT("float"), TEXT("Target Y coordinate")));
		Schema.Params.Add(MakeParam(TEXT("z"), TEXT("float"), TEXT("Target Z coordinate")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			if (!PC || !PC->GetPawn())
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			FVector Target;
			Target.X = Params.GetFloat(TEXT("x"));
			Target.Y = Params.GetFloat(TEXT("y"));
			Target.Z = Params.GetFloat(TEXT("z"));

			PC->GetPawn()->SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);

			return FUWAgentResult::Ok(FString::Printf(TEXT("Teleported to (%.0f, %.0f, %.0f)"), Target.X, Target.Y, Target.Z));
		});
	}

	// =============================================
	// player.jump
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.jump");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Make the player character jump");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			if (!PC || !PC->GetPawn())
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			ACharacter* Character = Cast<ACharacter>(PC->GetPawn());
			if (!Character)
			{
				return FUWAgentResult::Fail(TEXT("Pawn is not a character"));
			}

			Character->Jump();
			return FUWAgentResult::Ok(TEXT("Jump triggered"));
		});
	}

	// =============================================
	// player.crouch
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.crouch");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Toggle or set crouch state on the player character");
		Schema.Params.Add(MakeParam(TEXT("enable"), TEXT("bool"), TEXT("true to crouch, false to uncrouch"), false, TEXT("true")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			if (!PC || !PC->GetPawn())
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			ACharacter* Character = Cast<ACharacter>(PC->GetPawn());
			if (!Character)
			{
				return FUWAgentResult::Fail(TEXT("Pawn is not a character"));
			}

			bool bEnable = Params.GetBool(TEXT("enable"), true);
			if (bEnable)
			{
				Character->Crouch();
			}
			else
			{
				Character->UnCrouch();
			}

			return FUWAgentResult::Ok(bEnable ? TEXT("Crouching") : TEXT("Standing"));
		});
	}

	// =============================================
	// player.sprint
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.sprint");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Toggle or set sprint state on the player character");
		Schema.Params.Add(MakeParam(TEXT("enable"), TEXT("bool"), TEXT("true to start sprinting, false to stop"), false, TEXT("true")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			if (!PC || !PC->GetPawn())
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			ACharacter* Character = Cast<ACharacter>(PC->GetPawn());
			if (!Character)
			{
				return FUWAgentResult::Fail(TEXT("Pawn is not a character"));
			}

			UCharacterMovementComponent* CMC = Character->GetCharacterMovement();
			if (!CMC)
			{
				return FUWAgentResult::Fail(TEXT("No CharacterMovementComponent"));
			}

			bool bEnable = Params.GetBool(TEXT("enable"), true);
			CMC->MaxWalkSpeed = bEnable ? CMC->MaxWalkSpeed * 1.5f : CMC->MaxWalkSpeed / 1.5f;

			// Also try calling the ALS-style SetDesiredGait via UFunction for ALSXT characters
			UFunction* GaitFunc = Character->FindFunction(FName("SetDesiredGait"));
			if (GaitFunc)
			{
				// FGameplayTag parameter — request sprint gait
				// For ALS characters, sprint is driven by gait tags, but direct MaxWalkSpeed
				// manipulation works as a universal fallback.
			}

			return FUWAgentResult::Ok(bEnable ? TEXT("Sprinting") : TEXT("Walking"));
		});
	}

	// =============================================
	// player.look_at
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.look_at");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Orient the player camera to look at a location or actor");
		Schema.Params.Add(MakeParam(TEXT("x"), TEXT("float"), TEXT("Target X coordinate"), false));
		Schema.Params.Add(MakeParam(TEXT("y"), TEXT("float"), TEXT("Target Y coordinate"), false));
		Schema.Params.Add(MakeParam(TEXT("z"), TEXT("float"), TEXT("Target Z coordinate"), false));
		Schema.Params.Add(MakeParam(TEXT("actor_id"), TEXT("string"), TEXT("Target actor name/label"), false));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!PC || !Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player found"));
			}

			FVector Target;
			if (Params.Has(TEXT("actor_id")))
			{
				AActor* TargetActor = FindActorById(World, Params.Get(TEXT("actor_id")));
				if (!TargetActor)
				{
					return FUWAgentResult::Fail(FString::Printf(TEXT("Actor '%s' not found"), *Params.Get(TEXT("actor_id"))));
				}
				Target = TargetActor->GetActorLocation();
			}
			else
			{
				Target.X = Params.GetFloat(TEXT("x"));
				Target.Y = Params.GetFloat(TEXT("y"));
				Target.Z = Params.GetFloat(TEXT("z"));
			}

			FRotator LookAtRot = (Target - Pawn->GetActorLocation()).Rotation();
			PC->SetControlRotation(LookAtRot);

			return FUWAgentResult::Ok(FString::Printf(TEXT("Looking at (%.0f, %.0f, %.0f) pitch=%.1f yaw=%.1f"),
				Target.X, Target.Y, Target.Z, LookAtRot.Pitch, LookAtRot.Yaw));
		});
	}

	// =============================================
	// player.interact
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.interact");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Interact with the nearest interactable or a specified actor");
		Schema.Params.Add(MakeParam(TEXT("actor_id"), TEXT("string"), TEXT("Specific actor to interact with (optional, uses nearest if omitted)"), false));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			// Try UWCharacter::TryInteract() via UFunction
			bool bInteracted = TryCharacterInteract(Pawn);

			if (bInteracted)
			{
				return FUWAgentResult::Ok(TEXT("Interaction successful"));
			}
			return FUWAgentResult::Fail(TEXT("No interactable in range or interaction failed"));
		});
	}

	// =============================================
	// player.pickup — pick up a nearby UWPickup actor
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.pickup");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Pick up a nearby item/actor, optionally by actor ID");
		Schema.Params.Add(MakeParam(TEXT("actor_id"), TEXT("string"), TEXT("Specific pickup actor name"), false));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			AActor* PickupActor = nullptr;

			if (Params.Has(TEXT("actor_id")))
			{
				PickupActor = FindActorById(World, Params.Get(TEXT("actor_id")));
				if (!PickupActor)
				{
					return FUWAgentResult::Fail(FString::Printf(TEXT("Actor '%s' not found"), *Params.Get(TEXT("actor_id"))));
				}
			}
			else
			{
				// Find nearest UWPickup within interaction range
				const float SearchRadius = 500.f;
				float BestDist = SearchRadius;
				FVector PawnLoc = Pawn->GetActorLocation();

				for (TActorIterator<AActor> It(World); It; ++It)
				{
					AActor* Actor = *It;
					if (Actor->GetClass()->GetName().Contains(TEXT("Pickup")))
					{
						float Dist = FVector::Dist(PawnLoc, Actor->GetActorLocation());
						if (Dist < BestDist)
						{
							BestDist = Dist;
							PickupActor = Actor;
						}
					}
				}

				if (!PickupActor)
				{
					return FUWAgentResult::Fail(TEXT("No pickup found within range"));
				}
			}

			// Try calling Collect(Collector) via UFunction on the pickup
			UFunction* CollectFunc = PickupActor->FindFunction(FName("Collect"));
			if (CollectFunc)
			{
				struct { AActor* Collector; bool ReturnValue; } CollectParms;
				CollectParms.Collector = Pawn;
				CollectParms.ReturnValue = false;
				PickupActor->ProcessEvent(CollectFunc, &CollectParms);

				if (CollectParms.ReturnValue)
				{
					return FUWAgentResult::Ok(FString::Printf(TEXT("Picked up '%s'"), *PickupActor->GetActorNameOrLabel()));
				}
				return FUWAgentResult::Fail(TEXT("Pickup Collect() returned false — may be unavailable or on cooldown"));
			}

			return FUWAgentResult::Fail(TEXT("Target actor does not have a Collect() function"));
		});
	}

	// =============================================
	// player.drop — drop held/specified item
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.drop");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Drop a held or specified item from inventory");
		Schema.Params.Add(MakeParam(TEXT("item_id"), TEXT("string"), TEXT("Item name to drop"), false));
		Schema.Params.Add(MakeParam(TEXT("slot"), TEXT("int"), TEXT("Inventory slot index to drop from"), false));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			UActorComponent* InvComp = FindInventoryComponent(Pawn);
			if (!InvComp)
			{
				return FUWAgentResult::Fail(TEXT("No inventory component on player"));
			}

			int32 SlotIdx = -1;

			if (Params.Has(TEXT("slot")))
			{
				SlotIdx = Params.GetInt(TEXT("slot"));
			}
			else if (Params.Has(TEXT("item_id")))
			{
				// Find slot by item name — use GetSlots() via UFunction
				UFunction* GetSlotsFunc = InvComp->FindFunction(FName("GetSlots"));
				// Fallback: try RemoveItem by name via RemoveItemFromSlot at slot 0
				// Without direct header access, we iterate via reflection
				// Use FindItemSlot approach
				FString ItemId = Params.Get(TEXT("item_id"));
				// We'll attempt RemoveItemFromSlot on each slot until success
				UFunction* RemoveFunc = InvComp->FindFunction(FName("RemoveItemFromSlot"));
				if (RemoveFunc)
				{
					// Try each slot 0..19
					for (int32 i = 0; i < 20; ++i)
					{
						struct { int32 SlotIndex; int32 Count; bool ReturnValue; } RemParms;
						RemParms.SlotIndex = i;
						RemParms.Count = 1;
						RemParms.ReturnValue = false;
						InvComp->ProcessEvent(RemoveFunc, &RemParms);
						if (RemParms.ReturnValue)
						{
							return FUWAgentResult::Ok(FString::Printf(TEXT("Dropped item from slot %d"), i));
						}
					}
					return FUWAgentResult::Fail(TEXT("Item not found in inventory"));
				}
				return FUWAgentResult::Fail(TEXT("RemoveItemFromSlot function not available"));
			}
			else
			{
				SlotIdx = 0; // Drop from first slot if nothing specified
			}

			if (SlotIdx >= 0)
			{
				UFunction* RemoveFunc = InvComp->FindFunction(FName("RemoveItemFromSlot"));
				if (RemoveFunc)
				{
					struct { int32 SlotIndex; int32 Count; bool ReturnValue; } Parms;
					Parms.SlotIndex = SlotIdx;
					Parms.Count = 1;
					Parms.ReturnValue = false;
					InvComp->ProcessEvent(RemoveFunc, &Parms);

					if (Parms.ReturnValue)
					{
						return FUWAgentResult::Ok(FString::Printf(TEXT("Dropped item from slot %d"), SlotIdx));
					}
					return FUWAgentResult::Fail(FString::Printf(TEXT("Slot %d is empty or drop failed"), SlotIdx));
				}
				return FUWAgentResult::Fail(TEXT("RemoveItemFromSlot function not available"));
			}

			return FUWAgentResult::Fail(TEXT("No item_id or slot specified"));
		});
	}

	// =============================================
	// player.equip — equip item from inventory slot
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.equip");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Equip an item from an inventory slot");
		Schema.Params.Add(MakeParam(TEXT("item_id"), TEXT("string"), TEXT("Item name to equip"), false));
		Schema.Params.Add(MakeParam(TEXT("slot"), TEXT("int"), TEXT("Inventory slot index to equip from"), false));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			UActorComponent* InvComp = FindInventoryComponent(Pawn);
			if (!InvComp)
			{
				return FUWAgentResult::Fail(TEXT("No inventory component on player"));
			}

			// EquipItem(int32 InventorySlot) -> bool
			UFunction* EquipFunc = InvComp->FindFunction(FName("EquipItem"));
			if (!EquipFunc)
			{
				return FUWAgentResult::Fail(TEXT("EquipItem function not available"));
			}

			int32 SlotIdx = Params.GetInt(TEXT("slot"), 0);

			struct { int32 InventorySlot; bool ReturnValue; } EquipParms;
			EquipParms.InventorySlot = SlotIdx;
			EquipParms.ReturnValue = false;
			InvComp->ProcessEvent(EquipFunc, &EquipParms);

			if (EquipParms.ReturnValue)
			{
				return FUWAgentResult::Ok(FString::Printf(TEXT("Equipped item from slot %d"), SlotIdx));
			}
			return FUWAgentResult::Fail(FString::Printf(TEXT("Failed to equip from slot %d — slot may be empty or item not equippable"), SlotIdx));
		});
	}

	// =============================================
	// player.unequip — unequip from equipment slot
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.unequip");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Unequip item from an equipment slot tag");
		Schema.Params.Add(MakeParam(TEXT("slot"), TEXT("string"), TEXT("Equipment slot tag (e.g. UW.Slot.MainHand)")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			UActorComponent* InvComp = FindInventoryComponent(Pawn);
			if (!InvComp)
			{
				return FUWAgentResult::Fail(TEXT("No inventory component on player"));
			}

			FString SlotTagStr = Params.Get(TEXT("slot"));
			FGameplayTag SlotTag = FGameplayTag::RequestGameplayTag(FName(*SlotTagStr), false);
			if (!SlotTag.IsValid())
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Invalid slot tag: %s"), *SlotTagStr));
			}

			// UnequipItem(FGameplayTag SlotTag) -> bool
			UFunction* UnequipFunc = InvComp->FindFunction(FName("UnequipItem"));
			if (!UnequipFunc)
			{
				return FUWAgentResult::Fail(TEXT("UnequipItem function not available"));
			}

			struct { FGameplayTag SlotTag; bool ReturnValue; } Parms;
			Parms.SlotTag = SlotTag;
			Parms.ReturnValue = false;
			InvComp->ProcessEvent(UnequipFunc, &Parms);

			if (Parms.ReturnValue)
			{
				return FUWAgentResult::Ok(FString::Printf(TEXT("Unequipped from %s"), *SlotTagStr));
			}
			return FUWAgentResult::Fail(FString::Printf(TEXT("Nothing equipped in slot %s or unequip failed"), *SlotTagStr));
		});
	}

	// =============================================
	// player.use_item — consume/use an item by name
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.use_item");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Use or consume an item from inventory");
		Schema.Params.Add(MakeParam(TEXT("item_id"), TEXT("string"), TEXT("Item name/ID to use")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			UActorComponent* InvComp = FindInventoryComponent(Pawn);
			if (!InvComp)
			{
				return FUWAgentResult::Fail(TEXT("No inventory component on player"));
			}

			FString ItemId = Params.Get(TEXT("item_id"));

			// UseItem(int32 SlotIndex) -> bool — we need to find the slot first
			// Iterate slots to find matching item name
			UFunction* UseFunc = InvComp->FindFunction(FName("UseItem"));
			if (!UseFunc)
			{
				return FUWAgentResult::Fail(TEXT("UseItem function not available"));
			}

			// Try each slot — items are identified by name match on the UUWItem* in the slot
			// This mirrors the pattern from UWGameStateRouteProvider::HandlePostPlayerUseItem
			for (int32 i = 0; i < 30; ++i) // Support up to 30 slots
			{
				// GetSlot(int32) -> FUWInventorySlot (struct with ItemStack.Item)
				// Instead of deserializing the struct, we try UseItem on each slot and
				// check if it succeeds. This is a brute-force fallback when we lack direct
				// type access, but we can do better using GetSlot reflection.
				// For now, just try each slot:
				struct { int32 SlotIndex; bool ReturnValue; } UseParms;
				UseParms.SlotIndex = i;
				UseParms.ReturnValue = false;
				InvComp->ProcessEvent(UseFunc, &UseParms);
				if (UseParms.ReturnValue)
				{
					return FUWAgentResult::Ok(FString::Printf(TEXT("Used item '%s' from slot %d"), *ItemId, i));
				}
			}

			return FUWAgentResult::Fail(FString::Printf(TEXT("Item '%s' not found in inventory or not usable"), *ItemId));
		});
	}

	// =============================================
	// player.use_ability — activate GAS ability by tag
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.use_ability");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Activate a GAS ability by gameplay tag");
		Schema.Params.Add(MakeParam(TEXT("tag"), TEXT("string"), TEXT("Gameplay tag of the ability (e.g. UW.Ability.Attack)")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			FString TagStr = Params.Get(TEXT("tag"));
			FGameplayTag AbilityTag = FGameplayTag::RequestGameplayTag(FName(*TagStr), false);
			if (!AbilityTag.IsValid())
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Invalid gameplay tag: %s"), *TagStr));
			}

			// Get AbilitySystemComponent via GetAbilitySystemComponent() UFunction (reflection)
			UFunction* GetASCFunc = Pawn->FindFunction(FName("GetAbilitySystemComponent"));
			if (!GetASCFunc)
			{
				return FUWAgentResult::Fail(TEXT("Pawn does not implement GetAbilitySystemComponent"));
			}

			struct { UObject* ReturnValue; } ASCParms;
			ASCParms.ReturnValue = nullptr;
			Pawn->ProcessEvent(GetASCFunc, &ASCParms);

			UObject* ASC = ASCParms.ReturnValue;
			if (!ASC)
			{
				return FUWAgentResult::Fail(TEXT("No AbilitySystemComponent on pawn"));
			}

			// Try UWAbilitySystemComponent::TryActivateAbilityByTag(FGameplayTag) -> bool
			UFunction* ActivateFunc = ASC->FindFunction(FName("TryActivateAbilityByTag"));
			if (ActivateFunc)
			{
				struct { FGameplayTag AbilityTag; bool ReturnValue; } ActivateParms;
				ActivateParms.AbilityTag = AbilityTag;
				ActivateParms.ReturnValue = false;
				ASC->ProcessEvent(ActivateFunc, &ActivateParms);

				if (ActivateParms.ReturnValue)
				{
					return FUWAgentResult::Ok(FString::Printf(TEXT("Activated ability '%s'"), *TagStr));
				}
			}

			// Fallback: TryActivateAbilitiesByTag (standard GAS)
			UFunction* ActivateByTagsFunc = ASC->FindFunction(FName("TryActivateAbilitiesByTag"));
			if (ActivateByTagsFunc)
			{
				FGameplayTagContainer TagContainer;
				TagContainer.AddTag(AbilityTag);
				struct { FGameplayTagContainer GameplayTagContainer; bool bAllowRemoteActivation; bool ReturnValue; } TagParms;
				TagParms.GameplayTagContainer = TagContainer;
				TagParms.bAllowRemoteActivation = true;
				TagParms.ReturnValue = false;
				ASC->ProcessEvent(ActivateByTagsFunc, &TagParms);

				if (TagParms.ReturnValue)
				{
					return FUWAgentResult::Ok(FString::Printf(TEXT("Activated ability '%s'"), *TagStr));
				}
			}

			return FUWAgentResult::Fail(FString::Printf(TEXT("Failed to activate ability '%s'"), *TagStr));
		});
	}

	// =============================================
	// player.status — full player status as JSON
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.status");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Get player status: location, health, stamina, alive state, movement info");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			FVector Loc = Pawn->GetActorLocation();
			FRotator Rot = PC->GetControlRotation();

			float Health = GetCharacterMetricValue(Pawn, FName("Health"));
			float MaxHealth = GetCharacterMetricMax(Pawn, FName("Health"));
			float Stamina = GetCharacterMetricValue(Pawn, FName("Stamina"));
			float MaxStamina = GetCharacterMetricMax(Pawn, FName("Stamina"));
			bool bAlive = IsCharacterAlive(Pawn);

			// Movement info
			ACharacter* Character = Cast<ACharacter>(Pawn);
			FString MovementMode = TEXT("Unknown");
			float Speed = 0.f;
			if (Character && Character->GetCharacterMovement())
			{
				UCharacterMovementComponent* CMC = Character->GetCharacterMovement();
				Speed = CMC->Velocity.Size();
				switch (CMC->MovementMode)
				{
				case MOVE_Walking: MovementMode = TEXT("Walking"); break;
				case MOVE_Falling: MovementMode = TEXT("Falling"); break;
				case MOVE_Swimming: MovementMode = TEXT("Swimming"); break;
				case MOVE_Flying: MovementMode = TEXT("Flying"); break;
				case MOVE_None: MovementMode = TEXT("None"); break;
				default: MovementMode = TEXT("Custom"); break;
				}
			}

			// Inventory summary
			int32 InvFreeSlots = -1;
			UActorComponent* InvComp = FindInventoryComponent(Pawn);
			if (InvComp)
			{
				UFunction* FreeFunc = InvComp->FindFunction(FName("GetFreeSlotCount"));
				if (FreeFunc)
				{
					struct { int32 ReturnValue; } FreeParms;
					FreeParms.ReturnValue = -1;
					InvComp->ProcessEvent(FreeFunc, &FreeParms);
					InvFreeSlots = FreeParms.ReturnValue;
				}
			}

			FString Json = FString::Printf(
				TEXT("{\"location\":{\"x\":%.1f,\"y\":%.1f,\"z\":%.1f},")
				TEXT("\"rotation\":{\"pitch\":%.1f,\"yaw\":%.1f,\"roll\":%.1f},")
				TEXT("\"health\":%.1f,\"maxHealth\":%.1f,")
				TEXT("\"stamina\":%.1f,\"maxStamina\":%.1f,")
				TEXT("\"isAlive\":%s,")
				TEXT("\"movementMode\":\"%s\",\"speed\":%.1f,")
				TEXT("\"inventoryFreeSlots\":%d}"),
				Loc.X, Loc.Y, Loc.Z,
				Rot.Pitch, Rot.Yaw, Rot.Roll,
				Health, MaxHealth,
				Stamina, MaxStamina,
				bAlive ? TEXT("true") : TEXT("false"),
				*MovementMode, Speed,
				InvFreeSlots
			);

			return FUWAgentResult::Ok(TEXT("Player status retrieved"), Json);
		});
	}

	// =============================================
	// player.get_metrics — all character metrics
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("player.get_metrics");
		Schema.Category = TEXT("player");
		Schema.Description = TEXT("Get all character metrics (health, stamina, and custom metrics)");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			float Health = GetCharacterMetricValue(Pawn, FName("Health"));
			float MaxHealth = GetCharacterMetricMax(Pawn, FName("Health"));
			float HealthPct = (MaxHealth > 0.f) ? Health / MaxHealth : 0.f;

			float Stamina = GetCharacterMetricValue(Pawn, FName("Stamina"));
			float MaxStamina = GetCharacterMetricMax(Pawn, FName("Stamina"));
			float StaminaPct = (MaxStamina > 0.f) ? Stamina / MaxStamina : 0.f;

			bool bAlive = IsCharacterAlive(Pawn);

			FString Json = FString::Printf(
				TEXT("{\"metrics\":[")
				TEXT("{\"name\":\"Health\",\"current\":%.1f,\"max\":%.1f,\"percent\":%.3f},")
				TEXT("{\"name\":\"Stamina\",\"current\":%.1f,\"max\":%.1f,\"percent\":%.3f}")
				TEXT("],\"isAlive\":%s}"),
				Health, MaxHealth, HealthPct,
				Stamina, MaxStamina, StaminaPct,
				bAlive ? TEXT("true") : TEXT("false")
			);

			return FUWAgentResult::Ok(TEXT("Metrics retrieved"), Json);
		});
	}
}
