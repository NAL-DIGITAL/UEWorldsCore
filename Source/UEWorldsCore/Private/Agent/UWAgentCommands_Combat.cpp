// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentControlSubsystem.h"
#include "Agent/UWAgentTypes.h"

#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UObject/UnrealType.h"
// NOTE: AbilitySystemComponent.h and AbilitySystemInterface.h are in GameplayAbilities module,
// which UEWorldsCore does not depend on. We access GAS via UFunction reflection instead.

// ============================================================================
// Local helper — same as in Player commands
// ============================================================================

static FUWAgentParamSchema MakeCombatParam(const FString& Name, const FString& Type,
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

static UActorComponent* FindWeaponComp(AActor* Actor)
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

// ============================================================================
// UUWAgentControlSubsystem::RegisterCombatCommands
// ============================================================================

void UUWAgentControlSubsystem::RegisterCombatCommands()
{
	// =============================================
	// combat.attack — attack with current weapon
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("combat.attack");
		Schema.Category = TEXT("combat");
		Schema.Description = TEXT("Attack with the current weapon. Uses UW.Ability.Attack tag via GAS, or fires weapon component.");
		Schema.Params.Add(MakeCombatParam(TEXT("target_id"), TEXT("string"), TEXT("Optional target actor name"), false));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			// First try: activate UW.Ability.Attack via GAS (reflection-based to avoid module dep)
			// Find AbilitySystemComponent via GetAbilitySystemComponent() UFunction
			UFunction* GetASCFunc = Pawn->FindFunction(FName("GetAbilitySystemComponent"));
			if (GetASCFunc)
			{
				struct { UObject* ReturnValue; } ASCParms;
				ASCParms.ReturnValue = nullptr;
				Pawn->ProcessEvent(GetASCFunc, &ASCParms);

				UObject* ASC = ASCParms.ReturnValue;
				if (ASC)
				{
					FGameplayTag AttackTag = FGameplayTag::RequestGameplayTag(FName("UW.Ability.Attack"), false);
					if (AttackTag.IsValid())
					{
						// UWAbilitySystemComponent::TryActivateAbilityByTag(FGameplayTag) -> bool
						UFunction* ActivateFunc = ASC->FindFunction(FName("TryActivateAbilityByTag"));
						if (ActivateFunc)
						{
							struct { FGameplayTag AbilityTag; bool ReturnValue; } ActParms;
							ActParms.AbilityTag = AttackTag;
							ActParms.ReturnValue = false;
							ASC->ProcessEvent(ActivateFunc, &ActParms);

							if (ActParms.ReturnValue)
							{
								return FUWAgentResult::Ok(TEXT("Attack ability activated"));
							}
						}

						// Fallback: TryActivateAbilitiesByTag (standard GAS function)
						UFunction* ActivateByTagsFunc = ASC->FindFunction(FName("TryActivateAbilitiesByTag"));
						if (ActivateByTagsFunc)
						{
							FGameplayTagContainer TagContainer;
							TagContainer.AddTag(AttackTag);
							struct { FGameplayTagContainer GameplayTagContainer; bool bAllowRemoteActivation; bool ReturnValue; } TagActParms;
							TagActParms.GameplayTagContainer = TagContainer;
							TagActParms.bAllowRemoteActivation = true;
							TagActParms.ReturnValue = false;
							ASC->ProcessEvent(ActivateByTagsFunc, &TagActParms);

							if (TagActParms.ReturnValue)
							{
								return FUWAgentResult::Ok(TEXT("Attack ability activated (standard GAS)"));
							}
						}
					}
				}
			}

			// Second try: fire via UWWeaponComponent
			UActorComponent* WeaponComp = FindWeaponComp(Pawn);
			if (WeaponComp)
			{
				UFunction* StartFireFunc = WeaponComp->FindFunction(FName("StartFire"));
				if (StartFireFunc)
				{
					WeaponComp->ProcessEvent(StartFireFunc, nullptr);
					return FUWAgentResult::Ok(TEXT("Weapon fired"));
				}
			}

			return FUWAgentResult::Fail(TEXT("No attack ability or weapon available"));
		});
	}

	// =============================================
	// combat.switch_weapon — switch active weapon slot
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("combat.switch_weapon");
		Schema.Category = TEXT("combat");
		Schema.Description = TEXT("Switch to a different weapon by slot name or cycle to next");
		Schema.Params.Add(MakeCombatParam(TEXT("slot"), TEXT("string"), TEXT("Weapon slot: Primary, Secondary, Melee, Special"), false));
		Schema.Params.Add(MakeCombatParam(TEXT("weapon_id"), TEXT("string"), TEXT("Weapon name/ID (alternative)"), false));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			UActorComponent* WeaponComp = FindWeaponComp(Pawn);
			if (!WeaponComp)
			{
				// Try QuickBar component as alternative
				for (UActorComponent* Comp : Pawn->GetComponents())
				{
					if (Comp && Comp->GetClass()->GetName().Contains(TEXT("QuickBarComponent")))
					{
						UFunction* CycleFunc = Comp->FindFunction(FName("CycleNext"));
						if (CycleFunc)
						{
							Comp->ProcessEvent(CycleFunc, nullptr);
							return FUWAgentResult::Ok(TEXT("Cycled to next quick bar slot"));
						}
					}
				}
				return FUWAgentResult::Fail(TEXT("No weapon component or quick bar on player"));
			}

			// SwitchWeapon(EUWWeaponSlot Slot)
			UFunction* SwitchFunc = WeaponComp->FindFunction(FName("SwitchWeapon"));
			if (!SwitchFunc)
			{
				return FUWAgentResult::Fail(TEXT("SwitchWeapon function not available"));
			}

			FString SlotStr = Params.Get(TEXT("slot"), TEXT("Primary"));
			// Map string to EUWWeaponSlot (uint8)
			uint8 SlotEnum = 0; // Primary
			if (SlotStr.Equals(TEXT("Secondary"), ESearchCase::IgnoreCase))
			{
				SlotEnum = 1;
			}
			else if (SlotStr.Equals(TEXT("Melee"), ESearchCase::IgnoreCase))
			{
				SlotEnum = 2;
			}
			else if (SlotStr.Equals(TEXT("Special"), ESearchCase::IgnoreCase))
			{
				SlotEnum = 3;
			}

			struct { uint8 Slot; } SwitchParms;
			SwitchParms.Slot = SlotEnum;
			WeaponComp->ProcessEvent(SwitchFunc, &SwitchParms);

			return FUWAgentResult::Ok(FString::Printf(TEXT("Switched to weapon slot: %s"), *SlotStr));
		});
	}

	// =============================================
	// combat.reload — reload current weapon
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("combat.reload");
		Schema.Category = TEXT("combat");
		Schema.Description = TEXT("Reload the currently equipped weapon");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			UActorComponent* WeaponComp = FindWeaponComp(Pawn);
			if (!WeaponComp)
			{
				return FUWAgentResult::Fail(TEXT("No weapon component on player"));
			}

			UFunction* ReloadFunc = WeaponComp->FindFunction(FName("Reload"));
			if (!ReloadFunc)
			{
				return FUWAgentResult::Fail(TEXT("Reload function not available"));
			}

			WeaponComp->ProcessEvent(ReloadFunc, nullptr);
			return FUWAgentResult::Ok(TEXT("Reload initiated"));
		});
	}

	// =============================================
	// combat.take_damage — apply damage to player (testing)
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("combat.take_damage");
		Schema.Category = TEXT("combat");
		Schema.Description = TEXT("Apply damage to the player character (for testing purposes)");
		Schema.Params.Add(MakeCombatParam(TEXT("amount"), TEXT("float"), TEXT("Damage amount to apply")));
		Schema.Params.Add(MakeCombatParam(TEXT("damage_type"), TEXT("string"), TEXT("Damage type tag (e.g. UW.Damage.Fire)"), false));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			float DamageAmount = Params.GetFloat(TEXT("amount"), 10.f);
			if (DamageAmount <= 0.f)
			{
				return FUWAgentResult::Fail(TEXT("Damage amount must be positive"));
			}

			// Resolve damage type — accept either a fully qualified path
			// (/Script/Module.SomeDamageType) or a short name. Fall back to the engine
			// default if the supplied identifier doesn't resolve.
			TSubclassOf<UDamageType> DamageTypeClass = UDamageType::StaticClass();
			FString DamageTypeName;
			if (Params.Has(TEXT("damage_type")))
			{
				DamageTypeName = Params.Get(TEXT("damage_type"));
			}
			if (!DamageTypeName.IsEmpty())
			{
				UClass* Resolved = nullptr;
				if (DamageTypeName.StartsWith(TEXT("/")))
				{
					Resolved = FindObject<UClass>(nullptr, *DamageTypeName);
				}
				else
				{
					Resolved = FindFirstObject<UClass>(*DamageTypeName, EFindFirstObjectOptions::None);
				}

				if (Resolved && Resolved->IsChildOf(UDamageType::StaticClass()))
				{
					DamageTypeClass = Resolved;
				}
				else
				{
					UE_LOG(LogTemp, Verbose, TEXT("[UWAgentControl] combat.take_damage: damage_type '%s' did not resolve to a UDamageType subclass; using default."), *DamageTypeName);
				}
			}

			// Use UGameplayStatics::ApplyDamage — universal UE damage path
			UGameplayStatics::ApplyDamage(
				Pawn,
				DamageAmount,
				nullptr, // No instigator controller (self-damage / test)
				nullptr, // No damage causer actor
				DamageTypeClass
			);

			return FUWAgentResult::Ok(FString::Printf(TEXT("Applied %.1f damage to player (type=%s)"),
				DamageAmount, *DamageTypeClass->GetName()));
		});
	}

	// =============================================
	// combat.get_state — weapon, ammo, combat info as JSON
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("combat.get_state");
		Schema.Category = TEXT("combat");
		Schema.Description = TEXT("Get current combat state: equipped weapon, ammo, and combat info");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (!Pawn)
			{
				return FUWAgentResult::Fail(TEXT("No player pawn"));
			}

			FString WeaponName = TEXT("None");
			FString WeaponSlot = TEXT("None");
			int32 CurrentAmmo = -1;
			bool bCanFire = false;

			UActorComponent* WeaponComp = FindWeaponComp(Pawn);
			if (WeaponComp)
			{
				// GetCurrentWeaponData() -> UUWWeaponData*
				UFunction* GetDataFunc = WeaponComp->FindFunction(FName("GetCurrentWeaponData"));
				if (GetDataFunc)
				{
					struct { UObject* ReturnValue; } DataParms;
					DataParms.ReturnValue = nullptr;
					WeaponComp->ProcessEvent(GetDataFunc, &DataParms);
					if (DataParms.ReturnValue)
					{
						WeaponName = DataParms.ReturnValue->GetName();
					}
				}

				// CanFire() -> bool
				UFunction* CanFireFunc = WeaponComp->FindFunction(FName("CanFire"));
				if (CanFireFunc)
				{
					struct { bool ReturnValue; } CanFireParms;
					CanFireParms.ReturnValue = false;
					WeaponComp->ProcessEvent(CanFireFunc, &CanFireParms);
					bCanFire = CanFireParms.ReturnValue;
				}

				// Read CurrentSlot via property reflection
				FByteProperty* SlotProp = CastField<FByteProperty>(WeaponComp->GetClass()->FindPropertyByName(FName("CurrentSlot")));
				if (!SlotProp)
				{
					// Try FEnumProperty for UE5.7 enum reflection
					FEnumProperty* EnumProp = CastField<FEnumProperty>(WeaponComp->GetClass()->FindPropertyByName(FName("CurrentSlot")));
					if (EnumProp)
					{
						const void* SlotPtr = EnumProp->ContainerPtrToValuePtr<void>(WeaponComp);
						int64 SlotVal = EnumProp->GetUnderlyingProperty()->GetSignedIntPropertyValue(SlotPtr);
						static const TCHAR* SlotNames[] = { TEXT("Primary"), TEXT("Secondary"), TEXT("Melee"), TEXT("Special") };
						WeaponSlot = (SlotVal >= 0 && SlotVal < 4) ? SlotNames[SlotVal] : TEXT("Unknown");
					}
				}
				else
				{
					const uint8* SlotPtr = SlotProp->ContainerPtrToValuePtr<uint8>(WeaponComp);
					if (SlotPtr)
					{
						uint8 SlotVal = *SlotPtr;
						static const TCHAR* SlotNames[] = { TEXT("Primary"), TEXT("Secondary"), TEXT("Melee"), TEXT("Special") };
						WeaponSlot = (SlotVal < 4) ? SlotNames[SlotVal] : TEXT("Unknown");
					}
				}

				// Read ammo from CurrentWeaponState.CurrentAmmo
				FStructProperty* StateProp = CastField<FStructProperty>(WeaponComp->GetClass()->FindPropertyByName(FName("CurrentWeaponState")));
				if (StateProp)
				{
					const void* StatePtr = StateProp->ContainerPtrToValuePtr<void>(WeaponComp);
					FProperty* AmmoProp = StateProp->Struct->FindPropertyByName(FName("CurrentAmmo"));
					if (AmmoProp)
					{
						const int32* AmmoPtr = AmmoProp->ContainerPtrToValuePtr<int32>(StatePtr);
						if (AmmoPtr)
						{
							CurrentAmmo = *AmmoPtr;
						}
					}
				}
			}

			// Check if GAS is available (via reflection)
			bool bHasGAS = false;
			UFunction* GetASCFunc = Pawn->FindFunction(FName("GetAbilitySystemComponent"));
			if (GetASCFunc)
			{
				struct { UObject* ReturnValue; } ASCParms;
				ASCParms.ReturnValue = nullptr;
				Pawn->ProcessEvent(GetASCFunc, &ASCParms);
				bHasGAS = (ASCParms.ReturnValue != nullptr);
			}

			FString Json = FString::Printf(
				TEXT("{\"weapon\":\"%s\",\"weaponSlot\":\"%s\",")
				TEXT("\"currentAmmo\":%d,\"canFire\":%s,")
				TEXT("\"hasGAS\":%s}"),
				*WeaponName, *WeaponSlot,
				CurrentAmmo, bCanFire ? TEXT("true") : TEXT("false"),
				bHasGAS ? TEXT("true") : TEXT("false")
			);

			return FUWAgentResult::Ok(TEXT("Combat state retrieved"), Json);
		});
	}
}
