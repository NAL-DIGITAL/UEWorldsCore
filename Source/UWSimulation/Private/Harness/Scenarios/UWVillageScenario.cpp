// Copyright NALWorlds Team. All Rights Reserved.

#include "Harness/Scenarios/UWVillageScenario.h"
#include "Harness/UWSimHarnessSubsystem.h"
#include "Core/UWInteractionTags.h"   // Affordance_Eat/Rest/Work
#include "Core/UWSimulationTags.h"    // Material_Organic_Wood

// UWAI components — included directly (UWAI does NOT depend on UWSimulation)
#include "AI/UWPersonalityComponent.h"
#include "AI/UWOpinionComponent.h"

// GAS
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"

// UE
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Modules/ModuleManager.h"   // FModuleManager::LoadModule for dynamic class pre-loading
#include "UObject/Class.h"

// ---------------------------------------------------------------------------
// Internal helpers
// ---------------------------------------------------------------------------

namespace UWVillageScenarioLocal
{
	/**
	 * Ensure a module DLL is loaded before looking up its classes.
	 * In automation-test headless worlds the plugin is listed in .uplugin but
	 * the DLL may not have been explicitly initialized yet; calling LoadModule
	 * is idempotent and safe to call multiple times.
	 */
	static void EnsureModuleLoaded(const FName ModuleName)
	{
		if (!FModuleManager::Get().IsModuleLoaded(ModuleName))
		{
			FModuleManager::Get().LoadModule(ModuleName);
		}
	}

	/**
	 * Look up a UClass by short name, pre-loading the module if necessary.
	 *
	 * Strategy (three-tier fallback for robustness in automation tests):
	 *   1. FindFirstObject — fast O(1) hash lookup (UE5 recommended API).
	 *   2. /Script/<Module>.<Class> path via FindObject with package outer.
	 *   3. TObjectIterator<UClass> — guaranteed linear scan of all live UObjects.
	 *
	 * ClassName is the full C++ class name including prefix e.g. "UUWNeedsAttributeSet".
	 */
	static UClass* FindOrLoadClass(const TCHAR* ModuleName, const TCHAR* ClassName)
	{
		EnsureModuleLoaded(FName(ModuleName));

		// Tier 1 — fast name-based search
		UClass* Cls = FindFirstObject<UClass>(ClassName, EFindFirstObjectOptions::None);
		if (Cls) return Cls;

		// Tier 2 — explicit package.object path
		FString FullPath = FString::Printf(TEXT("/Script/%s.%s"), ModuleName, ClassName);
		Cls = FindObject<UClass>(nullptr, *FullPath);
		if (Cls) return Cls;

		// Tier 3 — exhaustive iterator (slow but guaranteed if class is registered)
		FName SearchName(ClassName);
		for (TObjectIterator<UClass> It; It; ++It)
		{
			if (It->GetFName() == SearchName)
			{
				return *It;
			}
		}

		return nullptr;
	}

	/**
	 * Instantiate a component class by its full script path and attach it to
	 * the actor.  Used for types in modules that already depend on UWSimulation
	 * (UWBio, UWPsych, UWMaterial) — including them would be circular.
	 *
	 * Returns the created component on success, nullptr if the class is not found.
	 */
	static UActorComponent* AddDynamicComponent(AActor* Actor,
	                                            const TCHAR* ModuleName,
	                                            const TCHAR* ClassScriptPath)
	{
		UClass* Cls = FindOrLoadClass(ModuleName, ClassScriptPath);
		if (!Cls || !Cls->IsChildOf(UActorComponent::StaticClass()))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("UWVillageScenario: class not found: %s — component skipped"), ClassScriptPath);
			return nullptr;
		}

		UActorComponent* Comp = NewObject<UActorComponent>(Actor, Cls);
		Actor->AddInstanceComponent(Comp);
		Comp->RegisterComponent();
		return Comp;
	}

	/**
	 * Add a UAttributeSet subclass to the given ASC via dynamic class lookup.
	 * Must be called BEFORE InitAbilityActorInfo.
	 */
	static void AddDynamicAttributeSet(UAbilitySystemComponent* ASC, AActor* Owner,
	                                   const TCHAR* ModuleName,
	                                   const TCHAR* ClassScriptPath)
	{
		UClass* Cls = FindOrLoadClass(ModuleName, ClassScriptPath);
		if (!Cls || !Cls->IsChildOf(UAttributeSet::StaticClass()))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("UWVillageScenario: attribute set class not found: %s — needs skipped"),
				ClassScriptPath);
			return;
		}
		UAttributeSet* AttrSet = NewObject<UAttributeSet>(Owner, Cls);
		ASC->AddAttributeSetSubobject(AttrSet);
	}

	/**
	 * Spawn a plain affordance marker actor and stamp it with an FName tag
	 * so the harness and any scenario inspector can identify it.
	 */
	static AActor* SpawnAffordanceActor(UWorld* World, UUWSimHarnessSubsystem* Harness,
	                                    FName AffordanceTagName)
	{
		const float X = static_cast<float>(Harness->RandRange(1500, 4000));
		const float Y = static_cast<float>(Harness->RandRange(-2000, 2000));

		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* A = World->SpawnActor<AActor>(AActor::StaticClass(),
		                                     FVector(X, Y, 0.f),
		                                     FRotator::ZeroRotator, P);
		if (A)
		{
			A->Tags.Add(AffordanceTagName);
		}
		return A;
	}
}

// ---------------------------------------------------------------------------
// IUWSimScenario implementation
// ---------------------------------------------------------------------------

void UUWVillageScenario::BuildScenario(UWorld* World,
                                       const FUWSimScenarioConfig& Config,
                                       TArray<FName>& OutAgentIds)
{
	UUWSimHarnessSubsystem* Harness = World->GetSubsystem<UUWSimHarnessSubsystem>();
	if (!Harness)
	{
		UE_LOG(LogTemp, Error, TEXT("UWVillageScenario: no UUWSimHarnessSubsystem found"));
		return;
	}

	// =========================================================================
	// Spawn agents
	// =========================================================================
	for (int32 i = 0; i < Config.AgentCount; ++i)
	{
		// Deterministic placement via harness RNG — never FMath::Rand
		const float X = static_cast<float>(Harness->RandRange(-1000, 1000));
		const float Y = static_cast<float>(Harness->RandRange(-1000, 1000));

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		AActor* Agent = World->SpawnActor<AActor>(AActor::StaticClass(),
		                                          FVector(X, Y, 0.f),
		                                          FRotator::ZeroRotator,
		                                          SpawnParams);
		if (!Agent)
		{
			UE_LOG(LogTemp, Warning, TEXT("UWVillageScenario: failed to spawn agent %d"), i);
			continue;
		}

		// ── 1. UAbilitySystemComponent ────────────────────────────────────────
		UAbilitySystemComponent* ASC = NewObject<UAbilitySystemComponent>(
			Agent, UAbilitySystemComponent::StaticClass());
		Agent->AddInstanceComponent(ASC);
		ASC->RegisterComponent();

		// ── 2. UUWNeedsAttributeSet (UWBio) ─────────────────────────────────────
		// Prefer injected class; fall back to dynamic lookup when not set.
		// (UWBio → UWSimulation cycle prevents compile-time include here.)
		{
			UClass* NeedsCls = NeedsAttributeSetClass
				? NeedsAttributeSetClass.Get()
				: UWVillageScenarioLocal::FindOrLoadClass(TEXT("UWBio"), TEXT("UUWNeedsAttributeSet"));

			if (NeedsCls && NeedsCls->IsChildOf(UAttributeSet::StaticClass()))
			{
				UAttributeSet* AttrSet = NewObject<UAttributeSet>(Agent, NeedsCls);
				ASC->AddAttributeSetSubobject(AttrSet);
			}
			else
			{
				UE_LOG(LogTemp, Warning,
					TEXT("UWVillageScenario: NeedsAttributeSet class unavailable — skipped"));
			}
		}

		// InitAbilityActorInfo after all attribute sets are registered
		ASC->InitAbilityActorInfo(Agent, Agent);

		// ── 3. UUWMemoryComponent (UWPsych) ──────────────────────────────────
		{
			UClass* MemCls = MemoryComponentClass
				? MemoryComponentClass.Get()
				: UWVillageScenarioLocal::FindOrLoadClass(TEXT("UWPsych"), TEXT("UUWMemoryComponent"));
			if (MemCls && MemCls->IsChildOf(UActorComponent::StaticClass()))
			{
				UActorComponent* C = NewObject<UActorComponent>(Agent, MemCls);
				Agent->AddInstanceComponent(C);
				C->RegisterComponent();
			}
			else
			{
				UE_LOG(LogTemp, Warning,
					TEXT("UWVillageScenario: MemoryComponent class unavailable — skipped"));
			}
		}

		// ── 4. UUWPsychEmotionComponent (UWPsych) ────────────────────────────
		{
			UClass* EmojiCls = EmotionComponentClass
				? EmotionComponentClass.Get()
				: UWVillageScenarioLocal::FindOrLoadClass(TEXT("UWPsych"), TEXT("UUWPsychEmotionComponent"));
			if (EmojiCls && EmojiCls->IsChildOf(UActorComponent::StaticClass()))
			{
				UActorComponent* C = NewObject<UActorComponent>(Agent, EmojiCls);
				Agent->AddInstanceComponent(C);
				C->RegisterComponent();
			}
			else
			{
				UE_LOG(LogTemp, Warning,
					TEXT("UWVillageScenario: EmotionComponent class unavailable — skipped"));
			}
		}

		// ── 5. UUWOpinionComponent (UWAI) — direct include, no cycle ─────────
		UUWOpinionComponent* Opinion = NewObject<UUWOpinionComponent>(
			Agent, UUWOpinionComponent::StaticClass());
		Agent->AddInstanceComponent(Opinion);
		Opinion->RegisterComponent();

		// ── 6. UUWPersonalityComponent (UWAI) — direct include, no cycle ─────
		// Chosen over UUWPsychPersonalityComponent because UUWOpinionComponent
		// and UUWRpaiStateAdapter both include AI/UWPersonalityComponent.h
		// (grep their .cpp) — this is the personality type the rest of UWAI reads.
		UUWPersonalityComponent* Personality = NewObject<UUWPersonalityComponent>(
			Agent, UUWPersonalityComponent::StaticClass());
		Agent->AddInstanceComponent(Personality);
		Personality->RegisterComponent();

		// ── Register with harness ─────────────────────────────────────────────
		FName AgentId = *FString::Printf(TEXT("Agent_%d"), i);
		Harness->RegisterAgent(AgentId, Agent);
		OutAgentIds.Add(AgentId);
	}

	// =========================================================================
	// Spawn affordance objects
	// =========================================================================
	// Tags are native FNativeGameplayTag externs from UWInteractionTags.h.
	// We stamp actors with the tag's FName so any tag-querying code can find them.
	const FName EatTagName  = UWTags::Affordance_Eat.GetTag().GetTagName();
	const FName RestTagName = UWTags::Affordance_Rest.GetTag().GetTagName();
	const FName WorkTagName = UWTags::Affordance_Work.GetTag().GetTagName();

	// 3× food stations
	for (int32 i = 0; i < 3; ++i)
	{
		UWVillageScenarioLocal::SpawnAffordanceActor(World, Harness, EatTagName);
	}

	// 3× beds / sleeping spots
	for (int32 i = 0; i < 3; ++i)
	{
		UWVillageScenarioLocal::SpawnAffordanceActor(World, Harness, RestTagName);
	}

	// 2× workbenches / job sites
	for (int32 i = 0; i < 2; ++i)
	{
		UWVillageScenarioLocal::SpawnAffordanceActor(World, Harness, WorkTagName);
	}

	// ── 1× flammable crate ────────────────────────────────────────────────────
	// Spawns a bare actor, attaches a UUWMaterialComponent (dynamic — UWMaterial
	// depends on UWSimulation), then sets MaterialTag to UW.Material.Organic.Wood
	// (a native tag with bCombustible=true in the material registry) via
	// FStructProperty reflection — we cannot call SetMaterial() directly since we
	// don't have the type available at compile time in this module.
	{
		const float CrateX = static_cast<float>(Harness->RandRange(1500, 4000));
		const float CrateY = static_cast<float>(Harness->RandRange(-2000, 2000));

		FActorSpawnParameters CP;
		CP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Crate = World->SpawnActor<AActor>(AActor::StaticClass(),
		                                          FVector(CrateX, CrateY, 0.f),
		                                          FRotator::ZeroRotator, CP);
		if (Crate)
		{
			Crate->Tags.Add(FName("Crate.Flammable"));

			// Attach material component (prefer injected class; fallback dynamic lookup)
			UClass* MatCls = MaterialComponentClass
				? MaterialComponentClass.Get()
				: UWVillageScenarioLocal::FindOrLoadClass(TEXT("UWMaterial"), TEXT("UUWMaterialComponent"));

			UActorComponent* MatComp = nullptr;
			if (MatCls && MatCls->IsChildOf(UActorComponent::StaticClass()))
			{
				MatComp = NewObject<UActorComponent>(Crate, MatCls);
				Crate->AddInstanceComponent(MatComp);
				MatComp->RegisterComponent();
			}

			if (MatComp)
			{
				// Set MaterialTag to UW.Material.Organic.Wood via property reflection.
				// UWTags::Material_Organic_Wood is a native tag in UWSimulationTags.h
				// (already a dep of UWSimulation) with IgnitionPointC=300 in registry.
				FStructProperty* MatTagProp = CastField<FStructProperty>(
					MatComp->GetClass()->FindPropertyByName(TEXT("MaterialTag")));
				if (MatTagProp && MatTagProp->Struct == FGameplayTag::StaticStruct())
				{
					FGameplayTag WoodTag = UWTags::Material_Organic_Wood.GetTag();
					*MatTagProp->ContainerPtrToValuePtr<FGameplayTag>(MatComp) = WoodTag;
				}
			}
		}
	}
}
