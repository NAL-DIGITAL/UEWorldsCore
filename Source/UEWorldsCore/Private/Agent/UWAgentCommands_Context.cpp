// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentControlSubsystem.h"
#include "Agent/UWAgentTypes.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"
#include "EngineUtils.h"
#include "Primitives/UWPrimitive.h"

// Forward-declare
class UUWHUDWidget;
class UUWWeaponComponent;

// ============================================================================
// Helpers
// ============================================================================

namespace AgentContextHelpers
{

static FString JsonToString(const TSharedRef<FJsonObject>& Json)
{
	FString Output;
	auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Output);
	FJsonSerializer::Serialize(Json, Writer);
	return Output;
}

static APawn* GetPlayerPawn(UWorld* World)
{
	APlayerController* PC = World->GetFirstPlayerController();
	return PC ? PC->GetPawn() : nullptr;
}

/** Collect UW-prefixed UPROPERTY values from an actor via reflection */
static TSharedPtr<FJsonObject> CollectUWProperties(AActor* Actor)
{
	auto PropsJson = MakeShared<FJsonObject>();
	if (!Actor) return PropsJson;

	UClass* ActorClass = Actor->GetClass();
	for (TFieldIterator<FProperty> PropIt(ActorClass); PropIt; ++PropIt)
	{
		FProperty* Prop = *PropIt;
		FString PropName = Prop->GetName();

		// Only include UW-relevant properties (skip internal UE ones)
		// Include: properties from UW* classes, or properties named with UW conventions
		bool bIsUWClass = Prop->GetOwnerClass()->GetName().StartsWith(TEXT("UW"));
		if (!bIsUWClass) continue;

		// Skip complex types, arrays, etc. — only simple values
		if (FFloatProperty* FloatProp = CastField<FFloatProperty>(Prop))
		{
			float Val = FloatProp->GetPropertyValue(FloatProp->ContainerPtrToValuePtr<void>(Actor));
			PropsJson->SetNumberField(PropName, Val);
		}
		else if (FDoubleProperty* DoubleProp = CastField<FDoubleProperty>(Prop))
		{
			double Val = DoubleProp->GetPropertyValue(DoubleProp->ContainerPtrToValuePtr<void>(Actor));
			PropsJson->SetNumberField(PropName, Val);
		}
		else if (FIntProperty* IntProp = CastField<FIntProperty>(Prop))
		{
			int32 Val = IntProp->GetPropertyValue(IntProp->ContainerPtrToValuePtr<void>(Actor));
			PropsJson->SetNumberField(PropName, Val);
		}
		else if (FBoolProperty* BoolProp = CastField<FBoolProperty>(Prop))
		{
			bool Val = BoolProp->GetPropertyValue(BoolProp->ContainerPtrToValuePtr<void>(Actor));
			PropsJson->SetBoolField(PropName, Val);
		}
		else if (FStrProperty* StrProp = CastField<FStrProperty>(Prop))
		{
			FString Val = StrProp->GetPropertyValue(StrProp->ContainerPtrToValuePtr<void>(Actor));
			PropsJson->SetStringField(PropName, Val);
		}
		else if (FNameProperty* NameProp = CastField<FNameProperty>(Prop))
		{
			FName Val = NameProp->GetPropertyValue(NameProp->ContainerPtrToValuePtr<void>(Actor));
			PropsJson->SetStringField(PropName, Val.ToString());
		}
		else if (FTextProperty* TextProp = CastField<FTextProperty>(Prop))
		{
			FText Val;
			TextProp->GetValue_InContainer(Actor, &Val);
			PropsJson->SetStringField(PropName, Val.ToString());
		}
		else if (FByteProperty* ByteProp = CastField<FByteProperty>(Prop))
		{
			uint8 Val = ByteProp->GetPropertyValue(ByteProp->ContainerPtrToValuePtr<void>(Actor));
			if (ByteProp->Enum)
			{
				PropsJson->SetStringField(PropName, ByteProp->Enum->GetNameStringByValue(Val));
			}
			else
			{
				PropsJson->SetNumberField(PropName, Val);
			}
		}
		else if (FEnumProperty* EnumProp = CastField<FEnumProperty>(Prop))
		{
			FNumericProperty* UnderlyingProp = EnumProp->GetUnderlyingProperty();
			int64 Val = 0;
			UnderlyingProp->GetValue_InContainer(Actor, &Val);
			if (const UEnum* Enum = EnumProp->GetEnum())
			{
				PropsJson->SetStringField(PropName, Enum->GetNameStringByValue(Val));
			}
			else
			{
				PropsJson->SetNumberField(PropName, static_cast<double>(Val));
			}
		}
	}

	return PropsJson;
}

/** Build a JSON object for an actor: class, location, state, connections, properties */
static TSharedPtr<FJsonObject> ActorToJson(AActor* Actor, bool bIncludeProperties)
{
	auto Json = MakeShared<FJsonObject>();
	if (!Actor) return Json;

	Json->SetStringField(TEXT("actorId"), Actor->GetName());
	Json->SetStringField(TEXT("class"), Actor->GetClass()->GetName());

	FVector Loc = Actor->GetActorLocation();
	auto LocJson = MakeShared<FJsonObject>();
	LocJson->SetNumberField(TEXT("x"), FMath::RoundToFloat(Loc.X));
	LocJson->SetNumberField(TEXT("y"), FMath::RoundToFloat(Loc.Y));
	LocJson->SetNumberField(TEXT("z"), FMath::RoundToFloat(Loc.Z));
	Json->SetObjectField(TEXT("location"), LocJson);

	FRotator Rot = Actor->GetActorRotation();
	if (!Rot.IsNearlyZero(1.0f))
	{
		auto RotJson = MakeShared<FJsonObject>();
		RotJson->SetNumberField(TEXT("pitch"), FMath::RoundToFloat(Rot.Pitch));
		RotJson->SetNumberField(TEXT("yaw"), FMath::RoundToFloat(Rot.Yaw));
		RotJson->SetNumberField(TEXT("roll"), FMath::RoundToFloat(Rot.Roll));
		Json->SetObjectField(TEXT("rotation"), RotJson);
	}

	// For primitives, include state and connections
	AUWPrimitive* Prim = Cast<AUWPrimitive>(Actor);
	if (Prim)
	{
		Json->SetStringField(TEXT("primitiveId"), Prim->PrimitiveID.ToString());

		static const TCHAR* StateNames[] = {TEXT("Inactive"), TEXT("Active"), TEXT("Disabled")};
		uint8 StateVal = static_cast<uint8>(Prim->CurrentState);
		Json->SetStringField(TEXT("state"),
			(StateVal < UE_ARRAY_COUNT(StateNames)) ? StateNames[StateVal] : TEXT("Unknown"));

		// Tags
		if (Prim->PrimitiveTags.Num() > 0)
		{
			TArray<TSharedPtr<FJsonValue>> TagsArr;
			for (const FGameplayTag& Tag : Prim->PrimitiveTags)
			{
				TagsArr.Add(MakeShared<FJsonValueString>(Tag.ToString()));
			}
			Json->SetArrayField(TEXT("tags"), TagsArr);
		}

		// Connections
		if (Prim->ConnectedPrimitives.Num() > 0)
		{
			TArray<TSharedPtr<FJsonValue>> ConnsArr;
			for (const AUWPrimitive* Target : Prim->ConnectedPrimitives)
			{
				if (Target)
				{
					ConnsArr.Add(MakeShared<FJsonValueString>(Target->GetName()));
				}
			}
			Json->SetArrayField(TEXT("connectedTo"), ConnsArr);
		}
	}

	if (bIncludeProperties)
	{
		Json->SetObjectField(TEXT("properties"), CollectUWProperties(Actor));
	}

	return Json;
}

} // namespace AgentContextHelpers

// ============================================================================
// UUWAgentControlSubsystem::RegisterContextCommands
// ============================================================================

void UUWAgentControlSubsystem::RegisterContextCommands()
{
	using namespace AgentContextHelpers;

	// ---- context.get_full_scene ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("context.get_full_scene");
		Schema.Category = TEXT("context");
		Schema.Description = TEXT("Comprehensive scene dump: all UW actors grouped by class, with locations, connections, and properties");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			auto RootJson = MakeShared<FJsonObject>();

			// Map metadata
			RootJson->SetStringField(TEXT("map"), World->GetMapName());
			RootJson->SetNumberField(TEXT("worldTime"), World->GetTimeSeconds());

			if (AGameModeBase* GM = World->GetAuthGameMode())
			{
				RootJson->SetStringField(TEXT("gameMode"), GM->GetClass()->GetName());
			}

			if (AGameStateBase* GS = World->GetGameState())
			{
				RootJson->SetNumberField(TEXT("playerCount"), GS->PlayerArray.Num());
			}

			// Camera info
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				if (PC->PlayerCameraManager)
				{
					FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
					FRotator CamRot = PC->PlayerCameraManager->GetCameraRotation();
					auto CamJson = MakeShared<FJsonObject>();
					CamJson->SetNumberField(TEXT("x"), FMath::RoundToFloat(CamLoc.X));
					CamJson->SetNumberField(TEXT("y"), FMath::RoundToFloat(CamLoc.Y));
					CamJson->SetNumberField(TEXT("z"), FMath::RoundToFloat(CamLoc.Z));
					CamJson->SetNumberField(TEXT("pitch"), FMath::RoundToFloat(CamRot.Pitch));
					CamJson->SetNumberField(TEXT("yaw"), FMath::RoundToFloat(CamRot.Yaw));
					RootJson->SetObjectField(TEXT("camera"), CamJson);
				}
			}

			// Collect all UW actors grouped by class
			TMap<FString, TArray<AActor*>> ActorsByClass;
			int32 TotalUW = 0;
			int32 TotalPrimitives = 0;

			for (TActorIterator<AActor> It(World); It; ++It)
			{
				AActor* Actor = *It;
				FString ClassName = Actor->GetClass()->GetName();
				if (!ClassName.StartsWith(TEXT("UW"))) continue;

				ActorsByClass.FindOrAdd(ClassName).Add(Actor);
				TotalUW++;
				if (Actor->IsA<AUWPrimitive>())
				{
					TotalPrimitives++;
				}
			}

			RootJson->SetNumberField(TEXT("totalUWActors"), TotalUW);
			RootJson->SetNumberField(TEXT("totalPrimitives"), TotalPrimitives);

			// Build actors-by-class structure
			auto ClassesJson = MakeShared<FJsonObject>();
			for (const auto& Pair : ActorsByClass)
			{
				TArray<TSharedPtr<FJsonValue>> ActorsArr;
				for (AActor* Actor : Pair.Value)
				{
					ActorsArr.Add(MakeShared<FJsonValueObject>(ActorToJson(Actor, true)));
				}
				ClassesJson->SetArrayField(Pair.Key, ActorsArr);
			}
			RootJson->SetObjectField(TEXT("actorsByClass"), ClassesJson);

			// Connections summary
			TArray<TSharedPtr<FJsonValue>> ConnectionsArr;
			for (TActorIterator<AUWPrimitive> PrimIt(World); PrimIt; ++PrimIt)
			{
				AUWPrimitive* Prim = *PrimIt;
				for (const AUWPrimitive* Target : Prim->ConnectedPrimitives)
				{
					if (Target)
					{
						auto ConnJson = MakeShared<FJsonObject>();
						ConnJson->SetStringField(TEXT("source"), Prim->GetName());
						ConnJson->SetStringField(TEXT("target"), Target->GetName());
						ConnectionsArr.Add(MakeShared<FJsonValueObject>(ConnJson));
					}
				}
			}
			RootJson->SetArrayField(TEXT("connections"), ConnectionsArr);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Scene: %d UW actors (%d primitives), %d connections"),
					TotalUW, TotalPrimitives, ConnectionsArr.Num()),
				JsonToString(RootJson));
		});
	}

	// ---- context.get_nearby ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("context.get_nearby");
		Schema.Category = TEXT("context");
		Schema.Description = TEXT("Get detailed nearby actors within radius, centered on given location or player camera");
		Schema.Params.Add({TEXT("x"), TEXT("float"), TEXT("Center X (default: camera)"), false, TEXT("")});
		Schema.Params.Add({TEXT("y"), TEXT("float"), TEXT("Center Y (default: camera)"), false, TEXT("")});
		Schema.Params.Add({TEXT("z"), TEXT("float"), TEXT("Center Z (default: camera)"), false, TEXT("")});
		Schema.Params.Add({TEXT("radius"), TEXT("float"), TEXT("Search radius in units"), false, TEXT("3000")});

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			// Determine center point
			FVector Center = FVector::ZeroVector;
			bool bHasCustomCenter = Params.Has(TEXT("x")) && Params.Has(TEXT("y")) && Params.Has(TEXT("z"));

			if (bHasCustomCenter)
			{
				Center.X = Params.GetFloat(TEXT("x"));
				Center.Y = Params.GetFloat(TEXT("y"));
				Center.Z = Params.GetFloat(TEXT("z"));
			}
			else
			{
				// Default to camera position
				if (APlayerController* PC = World->GetFirstPlayerController())
				{
					if (PC->PlayerCameraManager)
					{
						Center = PC->PlayerCameraManager->GetCameraLocation();
					}
					else if (APawn* Pawn = PC->GetPawn())
					{
						Center = Pawn->GetActorLocation();
					}
				}
			}

			float Radius = Params.GetFloat(TEXT("radius"), 3000.0f);
			float RadiusSq = Radius * Radius;

			// Collect and sort nearby UW actors by distance
			struct FNearbyEntry
			{
				AActor* Actor;
				float Distance;
			};
			TArray<FNearbyEntry> NearbyActors;

			for (TActorIterator<AActor> It(World); It; ++It)
			{
				AActor* Actor = *It;
				FString ClassName = Actor->GetClass()->GetName();
				if (!ClassName.StartsWith(TEXT("UW"))) continue;

				float DistSq = FVector::DistSquared(Actor->GetActorLocation(), Center);
				if (DistSq <= RadiusSq)
				{
					NearbyActors.Add({Actor, FMath::Sqrt(DistSq)});
				}
			}

			// Sort by distance
			NearbyActors.Sort([](const FNearbyEntry& A, const FNearbyEntry& B) { return A.Distance < B.Distance; });

			auto RootJson = MakeShared<FJsonObject>();
			auto CenterJson = MakeShared<FJsonObject>();
			CenterJson->SetNumberField(TEXT("x"), Center.X);
			CenterJson->SetNumberField(TEXT("y"), Center.Y);
			CenterJson->SetNumberField(TEXT("z"), Center.Z);
			RootJson->SetObjectField(TEXT("center"), CenterJson);
			RootJson->SetNumberField(TEXT("radius"), Radius);
			RootJson->SetNumberField(TEXT("count"), NearbyActors.Num());

			TArray<TSharedPtr<FJsonValue>> ActorsArr;
			// Cap at 50 to avoid enormous payloads
			int32 MaxActors = FMath::Min(NearbyActors.Num(), 50);
			for (int32 i = 0; i < MaxActors; i++)
			{
				auto ActorJson = ActorToJson(NearbyActors[i].Actor, true);
				ActorJson->SetNumberField(TEXT("distance"), FMath::RoundToFloat(NearbyActors[i].Distance));
				ActorsArr.Add(MakeShared<FJsonValueObject>(ActorJson));
			}
			RootJson->SetArrayField(TEXT("actors"), ActorsArr);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("%d actors within %.0f units"), NearbyActors.Num(), Radius),
				JsonToString(RootJson));
		});
	}

	// ---- context.get_widget_states ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("context.get_widget_states");
		Schema.Category = TEXT("context");
		Schema.Description = TEXT("List all active UW widgets and their visibility/activation state");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			// Find UUWHUDWidget class and UCommonActivatableWidget class
			static UClass* HUDWidgetClass = nullptr;
			if (!HUDWidgetClass)
			{
				HUDWidgetClass = FindObject<UClass>(nullptr, TEXT("/Script/UWCommonUI.UWHUDWidget"));
			}

			static UClass* ActivatableClass = nullptr;
			if (!ActivatableClass)
			{
				ActivatableClass = FindObject<UClass>(nullptr, TEXT("/Script/CommonUI.CommonActivatableWidget"));
			}

			TArray<TSharedPtr<FJsonValue>> WidgetsArr;

			// Iterate all UUWHUDWidget instances
			if (HUDWidgetClass)
			{
				for (TObjectIterator<UObject> It; It; ++It)
				{
					if (!It->IsA(HUDWidgetClass)) continue;

					// Only include widgets whose world matches
					UObject* Outer = It->GetOuter();
					// Widgets are typically in the player's viewport, check if valid
					if (!It->IsValidLowLevel()) continue;

					auto WidgetJson = MakeShared<FJsonObject>();
					WidgetJson->SetStringField(TEXT("name"), It->GetName());
					WidgetJson->SetStringField(TEXT("class"), It->GetClass()->GetName());

					// Try to check IsActivated via reflection
					UFunction* IsActivatedFunc = It->GetClass()->FindFunctionByName(TEXT("IsActivated"));
					if (IsActivatedFunc)
					{
						struct FIsActivatedParams { bool ReturnValue; };
						FIsActivatedParams Result;
						Result.ReturnValue = false;
						const_cast<UObject*>(*It)->ProcessEvent(IsActivatedFunc, &Result);
						WidgetJson->SetBoolField(TEXT("isActivated"), Result.ReturnValue);
					}

					// Try to check Visibility
					UFunction* GetVisFunc = It->GetClass()->FindFunctionByName(TEXT("GetVisibility"));
					if (GetVisFunc)
					{
						struct FGetVisParams { uint8 ReturnValue; };
						FGetVisParams VisResult;
						VisResult.ReturnValue = 0;
						const_cast<UObject*>(*It)->ProcessEvent(GetVisFunc, &VisResult);
						// ESlateVisibility::Visible = 0, HitTestInvisible = 1, SelfHitTestInvisible = 2, Collapsed = 3, Hidden = 4
						static const TCHAR* VisNames[] = {
							TEXT("Visible"), TEXT("HitTestInvisible"), TEXT("SelfHitTestInvisible"),
							TEXT("Collapsed"), TEXT("Hidden")
						};
						WidgetJson->SetStringField(TEXT("visibility"),
							(VisResult.ReturnValue < UE_ARRAY_COUNT(VisNames)) ? VisNames[VisResult.ReturnValue] : TEXT("Unknown"));
					}

					// Check if bound to character
					UFunction* GetBoundFunc = It->GetClass()->FindFunctionByName(TEXT("GetBoundCharacter"));
					if (GetBoundFunc)
					{
						struct FGetBoundParams { UObject* ReturnValue; };
						FGetBoundParams BoundResult;
						BoundResult.ReturnValue = nullptr;
						const_cast<UObject*>(*It)->ProcessEvent(GetBoundFunc, &BoundResult);
						WidgetJson->SetBoolField(TEXT("hasBoundCharacter"), BoundResult.ReturnValue != nullptr);
					}

					WidgetsArr.Add(MakeShared<FJsonValueObject>(WidgetJson));
				}
			}

			auto RootJson = MakeShared<FJsonObject>();
			RootJson->SetArrayField(TEXT("widgets"), WidgetsArr);
			RootJson->SetNumberField(TEXT("count"), WidgetsArr.Num());

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("%d UW widgets found"), WidgetsArr.Num()),
				JsonToString(RootJson));
		});
	}

	// ---- context.get_combat_info ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("context.get_combat_info");
		Schema.Category = TEXT("context");
		Schema.Description = TEXT("Get detailed combat state: equipped weapon, ammo, combat attributes, active modifiers");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APawn* Pawn = GetPlayerPawn(World);
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn found"));
			}

			auto RootJson = MakeShared<FJsonObject>();

			// --- Character Health/Stamina ---
			// Try to read metrics from UWCharacter
			UClass* CharClass = Pawn->GetClass();
			bool bIsUWChar = CharClass->GetName().StartsWith(TEXT("UW"));

			if (bIsUWChar)
			{
				// Read Health via GetHealth()
				UFunction* GetHealthFunc = CharClass->FindFunctionByName(TEXT("GetHealth"));
				if (GetHealthFunc)
				{
					struct FGetFloatParams { float ReturnValue; };
					FGetFloatParams Result;
					Result.ReturnValue = 0.0f;
					Pawn->ProcessEvent(GetHealthFunc, &Result);
					RootJson->SetNumberField(TEXT("health"), Result.ReturnValue);
				}

				UFunction* GetHealthPctFunc = CharClass->FindFunctionByName(TEXT("GetHealthPercent"));
				if (GetHealthPctFunc)
				{
					struct FGetFloatParams { float ReturnValue; };
					FGetFloatParams Result;
					Result.ReturnValue = 0.0f;
					Pawn->ProcessEvent(GetHealthPctFunc, &Result);
					RootJson->SetNumberField(TEXT("healthPercent"), Result.ReturnValue);
				}

				UFunction* GetStaminaFunc = CharClass->FindFunctionByName(TEXT("GetStamina"));
				if (GetStaminaFunc)
				{
					struct FGetFloatParams { float ReturnValue; };
					FGetFloatParams Result;
					Result.ReturnValue = 0.0f;
					Pawn->ProcessEvent(GetStaminaFunc, &Result);
					RootJson->SetNumberField(TEXT("stamina"), Result.ReturnValue);
				}

				// IsAlive, IsDead
				UFunction* IsAliveFunc = CharClass->FindFunctionByName(TEXT("IsAlive"));
				if (IsAliveFunc)
				{
					struct FBoolResult { bool ReturnValue; };
					FBoolResult Result;
					Result.ReturnValue = true;
					Pawn->ProcessEvent(IsAliveFunc, &Result);
					RootJson->SetBoolField(TEXT("isAlive"), Result.ReturnValue);
				}

				// Active modifiers
				FArrayProperty* ModsProp = CastField<FArrayProperty>(CharClass->FindPropertyByName(TEXT("ActiveModifiers")));
				if (ModsProp)
				{
					FScriptArrayHelper ModsHelper(ModsProp, ModsProp->ContainerPtrToValuePtr<void>(Pawn));
					RootJson->SetNumberField(TEXT("activeModifierCount"), ModsHelper.Num());
				}
			}

			// --- Weapon Component ---
			static UClass* WeaponCompClass = nullptr;
			if (!WeaponCompClass)
			{
				WeaponCompClass = FindObject<UClass>(nullptr, TEXT("/Script/UWCombat.UWWeaponComponent"));
			}

			UActorComponent* WeaponComp = WeaponCompClass ? Pawn->FindComponentByClass(WeaponCompClass) : nullptr;
			if (WeaponComp)
			{
				auto WeaponJson = MakeShared<FJsonObject>();

				// CurrentSlot (EUWWeaponSlot)
				if (FProperty* SlotProp = WeaponComp->GetClass()->FindPropertyByName(TEXT("CurrentSlot")))
				{
					uint8 SlotVal = 0;
					if (FByteProperty* ByteSlot = CastField<FByteProperty>(SlotProp))
					{
						SlotVal = ByteSlot->GetPropertyValue(ByteSlot->ContainerPtrToValuePtr<void>(WeaponComp));
					}
					else if (FEnumProperty* EnumSlot = CastField<FEnumProperty>(SlotProp))
					{
						EnumSlot->GetUnderlyingProperty()->GetValue_InContainer(WeaponComp, &SlotVal);
					}
					static const TCHAR* SlotNames[] = {TEXT("Primary"), TEXT("Secondary"), TEXT("Melee"), TEXT("Special")};
					WeaponJson->SetStringField(TEXT("currentSlot"),
						(SlotVal < UE_ARRAY_COUNT(SlotNames)) ? SlotNames[SlotVal] : TEXT("Unknown"));
				}

				// CurrentWeaponState — read ammo, reload, firing state
				FStructProperty* StateProp = CastField<FStructProperty>(
					WeaponComp->GetClass()->FindPropertyByName(TEXT("CurrentWeaponState")));
				if (StateProp)
				{
					const uint8* StateData = StateProp->ContainerPtrToValuePtr<uint8>(WeaponComp);
					UScriptStruct* StateStruct = StateProp->Struct;

					if (FIntProperty* AmmoProp = CastField<FIntProperty>(StateStruct->FindPropertyByName(TEXT("CurrentAmmo"))))
					{
						WeaponJson->SetNumberField(TEXT("currentAmmo"),
							AmmoProp->GetPropertyValue(AmmoProp->ContainerPtrToValuePtr<void>(StateData)));
					}
					if (FIntProperty* ReserveProp = CastField<FIntProperty>(StateStruct->FindPropertyByName(TEXT("ReserveAmmo"))))
					{
						WeaponJson->SetNumberField(TEXT("reserveAmmo"),
							ReserveProp->GetPropertyValue(ReserveProp->ContainerPtrToValuePtr<void>(StateData)));
					}
					if (FBoolProperty* ReloadProp = CastField<FBoolProperty>(StateStruct->FindPropertyByName(TEXT("bIsReloading"))))
					{
						WeaponJson->SetBoolField(TEXT("isReloading"),
							ReloadProp->GetPropertyValue(ReloadProp->ContainerPtrToValuePtr<void>(StateData)));
					}
					if (FBoolProperty* FiringProp = CastField<FBoolProperty>(StateStruct->FindPropertyByName(TEXT("bIsFiring"))))
					{
						WeaponJson->SetBoolField(TEXT("isFiring"),
							FiringProp->GetPropertyValue(FiringProp->ContainerPtrToValuePtr<void>(StateData)));
					}
				}

				// GetCurrentWeaponStats() for weapon detail
				UFunction* GetStatsFunc = WeaponComp->GetClass()->FindFunctionByName(TEXT("GetCurrentWeaponStats"));
				if (GetStatsFunc)
				{
					// Allocate properly sized buffer for the function's parameter frame
					uint8* StatsBuf = static_cast<uint8*>(FMemory_Alloca(GetStatsFunc->ParmsSize));
					FMemory::Memzero(StatsBuf, GetStatsFunc->ParmsSize);
					GetStatsFunc->InitializeStruct(StatsBuf);
					WeaponComp->ProcessEvent(GetStatsFunc, StatsBuf);

					// Find the return value struct within the function params
					auto StatsJson = MakeShared<FJsonObject>();
					for (TFieldIterator<FProperty> PropIt(GetStatsFunc); PropIt; ++PropIt)
					{
						FProperty* Prop = *PropIt;
						if (!Prop->HasAnyPropertyFlags(CPF_ReturnParm)) continue;

						if (FStructProperty* RetProp = CastField<FStructProperty>(Prop))
						{
							const uint8* RetData = RetProp->ContainerPtrToValuePtr<uint8>(StatsBuf);
							UScriptStruct* RetStruct = RetProp->Struct;

							if (FFloatProperty* DmgProp = CastField<FFloatProperty>(RetStruct->FindPropertyByName(TEXT("Damage"))))
							{
								StatsJson->SetNumberField(TEXT("damage"),
									DmgProp->GetPropertyValue(DmgProp->ContainerPtrToValuePtr<void>(RetData)));
							}
							if (FFloatProperty* RateProp = CastField<FFloatProperty>(RetStruct->FindPropertyByName(TEXT("FireRate"))))
							{
								StatsJson->SetNumberField(TEXT("fireRate"),
									RateProp->GetPropertyValue(RateProp->ContainerPtrToValuePtr<void>(RetData)));
							}
							if (FFloatProperty* RangeProp = CastField<FFloatProperty>(RetStruct->FindPropertyByName(TEXT("Range"))))
							{
								StatsJson->SetNumberField(TEXT("range"),
									RangeProp->GetPropertyValue(RangeProp->ContainerPtrToValuePtr<void>(RetData)));
							}
							if (FIntProperty* MagProp = CastField<FIntProperty>(RetStruct->FindPropertyByName(TEXT("MagazineSize"))))
							{
								StatsJson->SetNumberField(TEXT("magazineSize"),
									MagProp->GetPropertyValue(MagProp->ContainerPtrToValuePtr<void>(RetData)));
							}
							if (FFloatProperty* SpreadProp = CastField<FFloatProperty>(RetStruct->FindPropertyByName(TEXT("Spread"))))
							{
								StatsJson->SetNumberField(TEXT("spread"),
									SpreadProp->GetPropertyValue(SpreadProp->ContainerPtrToValuePtr<void>(RetData)));
							}
							if (FFloatProperty* ReloadProp = CastField<FFloatProperty>(RetStruct->FindPropertyByName(TEXT("ReloadTime"))))
							{
								StatsJson->SetNumberField(TEXT("reloadTime"),
									ReloadProp->GetPropertyValue(ReloadProp->ContainerPtrToValuePtr<void>(RetData)));
							}
							if (FFloatProperty* HeadProp = CastField<FFloatProperty>(RetStruct->FindPropertyByName(TEXT("HeadshotMultiplier"))))
							{
								StatsJson->SetNumberField(TEXT("headshotMultiplier"),
									HeadProp->GetPropertyValue(HeadProp->ContainerPtrToValuePtr<void>(RetData)));
							}
						}
					}
					GetStatsFunc->DestroyStruct(StatsBuf);
					WeaponJson->SetObjectField(TEXT("stats"), StatsJson);
				}

				// GetCurrentWeaponData() for weapon name
				UFunction* GetDataFunc = WeaponComp->GetClass()->FindFunctionByName(TEXT("GetCurrentWeaponData"));
				if (GetDataFunc)
				{
					struct FGetDataResult { UObject* ReturnValue; };
					FGetDataResult DataResult;
					DataResult.ReturnValue = nullptr;
					WeaponComp->ProcessEvent(GetDataFunc, &DataResult);

					if (DataResult.ReturnValue)
					{
						WeaponJson->SetStringField(TEXT("weaponName"), DataResult.ReturnValue->GetName());
					}
					else
					{
						WeaponJson->SetStringField(TEXT("weaponName"), TEXT("None"));
					}
				}

				RootJson->SetObjectField(TEXT("weapon"), WeaponJson);
			}

			// --- Combat Attribute Set ---
			// Try to get ASC and read combat attributes
			static UClass* CombatAttrClass = nullptr;
			if (!CombatAttrClass)
			{
				CombatAttrClass = FindObject<UClass>(nullptr, TEXT("/Script/UWCombat.UWCombatAttributeSet"));
			}

			UFunction* GetASCFunc = CharClass->FindFunctionByName(TEXT("GetAbilitySystemComponent"));
			if (GetASCFunc && CombatAttrClass)
			{
				struct FGetASCResult { UObject* ReturnValue; };
				FGetASCResult ASCResult;
				ASCResult.ReturnValue = nullptr;
				Pawn->ProcessEvent(GetASCFunc, &ASCResult);

				if (ASCResult.ReturnValue)
				{
					// Find the combat attribute set on the ASC
					UFunction* GetSetFunc = ASCResult.ReturnValue->GetClass()->FindFunctionByName(TEXT("GetAttributeSet"));
					// Since GetAttributeSet is templated, read attributes directly from the attribute set object
					for (TObjectIterator<UObject> It; It; ++It)
					{
						if (It->IsA(CombatAttrClass) && It->GetOuter() == ASCResult.ReturnValue)
						{
							auto CombatJson = MakeShared<FJsonObject>();
							// Read all float attributes
							static const TCHAR* AttrNames[] = {
								TEXT("BaseDamage"), TEXT("MeleeDamageMultiplier"), TEXT("RangedDamageMultiplier"),
								TEXT("Armor"), TEXT("ArmorPenetration"), TEXT("Toughness"),
								TEXT("IncomingDamageMultiplier"), TEXT("CritChance"), TEXT("CritDamage"), TEXT("BlockChance")
							};

							for (const TCHAR* AttrName : AttrNames)
							{
								// FGameplayAttributeData is a struct with BaseValue and CurrentValue
								FStructProperty* AttrProp = CastField<FStructProperty>(
									CombatAttrClass->FindPropertyByName(AttrName));
								if (AttrProp)
								{
									const uint8* AttrData = AttrProp->ContainerPtrToValuePtr<uint8>(*It);
									// FGameplayAttributeData has float BaseValue at offset 0 and float CurrentValue at offset 4
									if (FFloatProperty* BaseValProp = CastField<FFloatProperty>(
											AttrProp->Struct->FindPropertyByName(TEXT("BaseValue"))))
									{
										float Val = BaseValProp->GetPropertyValue(
											BaseValProp->ContainerPtrToValuePtr<void>(AttrData));
										CombatJson->SetNumberField(AttrName, Val);
									}
								}
							}

							RootJson->SetObjectField(TEXT("combatAttributes"), CombatJson);
							break;
						}
					}
				}
			}

			return FUWAgentResult::Ok(TEXT("Combat info retrieved"), JsonToString(RootJson));
		});
	}
}
