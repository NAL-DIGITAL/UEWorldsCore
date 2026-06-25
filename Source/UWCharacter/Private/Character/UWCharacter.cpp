// Copyright NALWorlds Team. All Rights Reserved.

#include "Character/UWCharacter.h"
#include "Engine/DamageEvents.h"
// Objects/UWWater.h intentionally NOT included — UWCharacter must not pull in UWObjects
// at link time. EnterWater/ExitWater take AActor* and use only base AActor methods.
#include "Core/UWReplicationMacros.h"
#include "Net/Core/PushModel/PushModel.h"
#include "Core/UWSubsystem.h"
#include "Core/UWCoreDelegates.h"
#include "Types/UWDamageTypes.h"
#include "Core/UWGameplayTags.h"
#include "Primitives/UWInteraction.h"
#include "UWCharacterModule.h"
#include "Kismet/GameplayStatics.h"
#include "Input/UWInputComponent.h"
#include "Input/UWInputConfig.h"
#include "Input/UWInputTags.h"
#include "EnhancedInputSubsystems.h"
#include "Utility/AlsGameplayTags.h"
#include "Utility/AlsxtStructs.h"
#include "Settings/AlsxtCollisionSettings.h"
#include "Bridges/UWAttributeSyncBridge.h"
#include "Settings/AlsCharacterSettings.h"
#include "Settings/AlsxtCharacterSettings.h"
#include "Settings/AlsxtCharacterAdvancedSettings.h"
#include "GameFramework/CharacterMovementComponent.h"

AUWCharacter::AUWCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;

	// ========== ALS/ALSXT Default Settings ==========
	// Without these, ALS/ALSXT crash on null dereference in Tick/BeginPlay/PossessedBy.
	// BP_UWCharacter MUST override these with proper DataAssets created in Editor:
	//   - Settings → DA_UW_AlsSettings (UAlsCharacterSettings)
	//   - ALSXTSettings → DA_UW_AlsxtSettings (UAlsxtCharacterSettings)
	//   - ALSXTAdvancedSettings → DA_UW_AlsxtAdvancedSettings (UAlsxtCharacterAdvancedSettings)
	//
	// These NewObject defaults are EMPTY safety nets — character works but has no tuning.
	// For full ALS locomotion, assign real DataAssets in BP_UWCharacter Blueprint defaults.

	if (!Settings)
	{
		Settings = NewObject<UAlsCharacterSettings>(this, TEXT("DefaultAlsSettings"));
	}
	if (!ALSXTSettings)
	{
		ALSXTSettings = NewObject<UAlsxtCharacterSettings>(this, TEXT("DefaultAlsxtSettings"));
	}
	if (!ALSXTAdvancedSettings)
	{
		ALSXTAdvancedSettings = NewObject<UAlsxtCharacterAdvancedSettings>(this, TEXT("DefaultAdvancedSettings"));
	}

	// Default health setup
	Health.MetricName = FName("Health");
	Health.CurrentValue = 100.0f;
	Health.MaxValue = 100.0f;
	Health.MinValue = 0.0f;
	Health.RegenRate = 0.0f;
	Health.bReplicated = false;  // GAS replicates Health; struct is local-only

	// Default stamina setup
	Stamina.MetricName = FName("Stamina");
	Stamina.CurrentValue = 100.0f;
	Stamina.MaxValue = 100.0f;
	Stamina.MinValue = 0.0f;
	Stamina.RegenRate = 10.0f;
	Stamina.RegenDelay = 1.0f;
	Stamina.bReplicated = false;  // GAS replicates Stamina; struct is local-only

	// Default life state
	CharacterLifeState = UWTags::State_Character_Alive;

	// GAS
	AbilitySystemComponent = CreateDefaultSubobject<UUWAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);

	AttributeSet = CreateDefaultSubobject<UUWAttributeSet>(TEXT("AttributeSet"));

	// Network optimization
	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::PlayerControlled;

	AttributeSyncBridge = CreateDefaultSubobject<UUWAttributeSyncBridge>(TEXT("AttributeSyncBridge"));

	GASManagedMetrics.Add(FName("Health"));
	GASManagedMetrics.Add(FName("Stamina"));
}

void AUWCharacter::GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const
{
	TagContainer = CharacterTags;
}

// ========== IAbilitySystemInterface ==========

UAbilitySystemComponent* AUWCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

// ========== GAS Initialization ==========

bool AUWCharacter::IsALSReady() const
{
	// ALS requires: Settings DataAsset + Mesh with AnimInstance
	// Without these, ALS crashes in RefreshMeshProperties, NotifyLocomotionModeChanged, etc.
	if (!Settings)
	{
		UE_LOG(LogTemp, Error, TEXT("AUWCharacter: ALS Settings DataAsset not assigned! "
			"Open BP_UWCharacter → Details → Als Character Settings → assign DA_AlsCharacterSettings."));
		return false;
	}
	if (!GetMesh() || !GetMesh()->GetAnimInstance())
	{
		UE_LOG(LogTemp, Error, TEXT("AUWCharacter: Mesh or AnimInstance is null! "
			"Open BP_UWCharacter → Mesh component → assign Skeletal Mesh + ALS Anim Blueprint."));
		return false;
	}
	return true;
}

void AUWCharacter::PossessedBy(AController* NewController)
{
	if (!IsALSReady())
	{
		// Bypass ALS chain entirely — go to ACharacter directly
		ACharacter::PossessedBy(NewController);
	}
	else
	{
		Super::PossessedBy(NewController);
	}
	InitializeAbilitySystem();
}

void AUWCharacter::Restart()
{
	if (!IsALSReady())
	{
		// Bypass ALS Restart (which accesses Settings + AnimInstance)
		ACharacter::Restart();
		return;
	}
	Super::Restart();
}

void AUWCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	InitializeAbilitySystem();
}

void AUWCharacter::InitializeAbilitySystem()
{
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);

		// Sync initial values from legacy metrics to GAS attributes
		if (AttributeSet)
		{
			AttributeSet->InitHealth(Health.CurrentValue);
			AttributeSet->InitMaxHealth(Health.MaxValue);
			AttributeSet->InitStamina(Stamina.CurrentValue);
			AttributeSet->InitMaxStamina(Stamina.MaxValue);
		}
	}
}

// ========== Input ==========

void AUWCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (!InputConfig)
	{
		UE_LOG(LogUWCharacter, Warning, TEXT("UWCharacter %s: No InputConfig assigned — input won't be bound. "
			"Assign a UUWInputConfig DataAsset in Blueprint defaults."), *GetName());
		return;
	}

	UUWInputComponent* UWIC = Cast<UUWInputComponent>(PlayerInputComponent);
	if (!UWIC)
	{
		UE_LOG(LogUWCharacter, Warning, TEXT("UWCharacter %s: InputComponent is not UUWInputComponent. "
			"Set DefaultInputComponentClass in project settings or player controller."), *GetName());
		return;
	}

	// Add platform-appropriate InputMappingContexts
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (const ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				UWIC->AddInputMappings(InputConfig, Subsystem);
			}
		}
	}

	// Bind native actions (movement, look, core mechanics)
	UWIC->BindNativeAction(InputConfig, UWTags::Input_Move, ETriggerEvent::Triggered, this, &ThisClass::Input_Move);
	UWIC->BindNativeAction(InputConfig, UWTags::Input_Look_Mouse, ETriggerEvent::Triggered, this, &ThisClass::Input_LookMouse);
	UWIC->BindNativeAction(InputConfig, UWTags::Input_Look_Stick, ETriggerEvent::Triggered, this, &ThisClass::Input_LookStick);
	UWIC->BindNativeAction(InputConfig, UWTags::Input_Jump, ETriggerEvent::Started, this, &ThisClass::Input_Jump);
	UWIC->BindNativeAction(InputConfig, UWTags::Input_Jump, ETriggerEvent::Completed, this, &ThisClass::Input_StopJump, false);
	UWIC->BindNativeAction(InputConfig, UWTags::Input_Sprint, ETriggerEvent::Started, this, &ThisClass::Input_Sprint);
	UWIC->BindNativeAction(InputConfig, UWTags::Input_Sprint, ETriggerEvent::Completed, this, &ThisClass::Input_StopSprint, false);
	UWIC->BindNativeAction(InputConfig, UWTags::Input_Crouch, ETriggerEvent::Started, this, &ThisClass::Input_Crouch);
	UWIC->BindNativeAction(InputConfig, UWTags::Input_Interact, ETriggerEvent::Started, this, &ThisClass::Input_Interact);
	UWIC->BindNativeAction(InputConfig, UWTags::Input_AutoRun, ETriggerEvent::Started, this, &ThisClass::Input_AutoRun);
	UWIC->BindNativeAction(InputConfig, UWTags::Input_Camera_Toggle, ETriggerEvent::Started, this, &ThisClass::Input_CameraToggle);

	// Bind ability actions (attack, reload, items, etc.) — auto-bridges to GAS
	UWIC->BindAbilityActions(InputConfig, this,
		&ThisClass::Input_AbilityInputTagPressed,
		&ThisClass::Input_AbilityInputTagReleased,
		AbilityInputBindHandles);

	UE_LOG(LogUWCharacter, Log, TEXT("UWCharacter %s: Input bound with config %s"),
		*GetName(), *GetNameSafe(InputConfig));
}

void AUWCharacter::Input_Move(const FInputActionValue& Value)
{
	const FVector2D MoveVector = Value.Get<FVector2D>();

	if (bAutoRunning && MoveVector.SizeSquared() > 0.01f)
	{
		bAutoRunning = false;
	}

	if (MoveVector.SizeSquared() > 0.0f)
	{
		const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
		const FVector ForwardDir = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDir = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		AddMovementInput(ForwardDir, MoveVector.Y);
		AddMovementInput(RightDir, MoveVector.X);
	}
}

void AUWCharacter::Input_LookMouse(const FInputActionValue& Value)
{
	const FVector2D LookVector = Value.Get<FVector2D>();
	AddControllerYawInput(LookVector.X * LookSensitivityMouse);
	AddControllerPitchInput(LookVector.Y * LookSensitivityMouse);
}

void AUWCharacter::Input_LookStick(const FInputActionValue& Value)
{
	const FVector2D LookVector = Value.Get<FVector2D>();
	const float DeltaTime = GetWorld()->GetDeltaSeconds();
	AddControllerYawInput(LookVector.X * LookSensitivityStick * DeltaTime);
	AddControllerPitchInput(LookVector.Y * LookSensitivityStick * DeltaTime);
}

void AUWCharacter::Input_Jump(const FInputActionValue& Value)
{
	Jump();
}

void AUWCharacter::Input_StopJump(const FInputActionValue& Value)
{
	StopJumping();
}

void AUWCharacter::Input_Sprint(const FInputActionValue& Value)
{
	if (bSprintToggle)
	{
		// Toggle mode
		if (GetDesiredGait() == AlsGaitTags::Sprinting)
		{
			SetDesiredGait(AlsGaitTags::Running);
		}
		else
		{
			SetDesiredGait(AlsGaitTags::Sprinting);
		}
	}
	else
	{
		// Hold mode — start sprint
		SetDesiredGait(AlsGaitTags::Sprinting);
	}
}

void AUWCharacter::Input_StopSprint(const FInputActionValue& Value)
{
	if (!bSprintToggle)
	{
		SetDesiredGait(AlsGaitTags::Running);
	}
}

void AUWCharacter::Input_Crouch(const FInputActionValue& Value)
{
	if (bCrouchToggle)
	{
		if (GetDesiredStance() == AlsStanceTags::Crouching)
		{
			SetDesiredStance(AlsStanceTags::Standing);
		}
		else
		{
			SetDesiredStance(AlsStanceTags::Crouching);
		}
	}
	else
	{
		SetDesiredStance(AlsStanceTags::Crouching);
	}
}

void AUWCharacter::Input_Interact(const FInputActionValue& Value)
{
	UpdateInteractionFocus();
	TryInteract();
}

void AUWCharacter::Input_AutoRun(const FInputActionValue& Value)
{
	bAutoRunning = !bAutoRunning;
}

void AUWCharacter::Input_CameraToggle(const FInputActionValue& Value)
{
	SetViewMode(GetViewMode() == AlsViewModeTags::ThirdPerson
		? AlsViewModeTags::FirstPerson
		: AlsViewModeTags::ThirdPerson);
}

void AUWCharacter::Input_AbilityInputTagPressed(FGameplayTag InputTag)
{
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->AbilityInputTagPressed(InputTag);
	}
}

void AUWCharacter::Input_AbilityInputTagReleased(FGameplayTag InputTag)
{
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->AbilityInputTagReleased(InputTag);
	}
}

void AUWCharacter::BeginPlay()
{
	if (!IsALSReady())
	{
		// Skip ALSXT chain entirely — go directly to ACharacter::BeginPlay
		// to avoid null crashes in ALSXT components that require Settings/Mesh/DataAssets
		ACharacter::BeginPlay();

		// Also disable tick — ALSXT Tick crashes on null held item/combat settings
		SetActorTickEnabled(false);

		UE_LOG(LogTemp, Warning, TEXT("AUWCharacter: ALS not ready — running as basic ACharacter (no animations). "
			"Configure BP_UWCharacter with Mesh + AnimBP + ALS/ALSXT DataAssets for full locomotion."));
	}
	else
	{
		Super::BeginPlay();
	}

	// Register with subsystem
	if (UUWSubsystem* Subsystem = GetSubsystem())
	{
		// Character registration could be added here if needed
	}

	// Create bridge components dynamically to avoid circular module dependencies.
	// UUWEquipmentVisualBridge lives in UWInventory, UUWCombatReactionBridge in UWCombat.
	auto TryCreateBridge = [this](const TCHAR* ClassPath, const TCHAR* CompName)
	{
		UClass* BridgeClass = StaticLoadClass(UActorComponent::StaticClass(), nullptr, ClassPath);
		if (BridgeClass && !FindComponentByClass(BridgeClass))
		{
			UActorComponent* Comp = NewObject<UActorComponent>(this, BridgeClass, FName(CompName));
			Comp->RegisterComponent();
		}
	};
	TryCreateBridge(TEXT("/Script/UWInventory.UUWEquipmentVisualBridge"), TEXT("EquipmentVisualBridge"));
	TryCreateBridge(TEXT("/Script/UWCombat.UUWCombatReactionBridge"), TEXT("CombatReactionBridge"));

	UE_LOG(LogUWCharacter, Verbose, TEXT("UWCharacter %s: BeginPlay"), *GetName());
}

void AUWCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(RespawnTimerHandle);

	Super::EndPlay(EndPlayReason);
}

void AUWCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (IsAlive())
	{
		// Auto-run: keep moving forward
		if (bAutoRunning)
		{
			const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
			const FVector ForwardDir = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
			AddMovementInput(ForwardDir, 1.0f);
		}

		UpdateMetricRegeneration(DeltaTime);
		UpdateModifiers(DeltaTime);
		UpdateSwimming(DeltaTime);
	}
}

void AUWCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	FDoRepLifetimeParams PushParams;
	PushParams.bIsPushBased = true;
	PushParams.Condition = COND_None;

	DOREPLIFETIME_WITH_PARAMS_FAST(AUWCharacter, CharacterID, PushParams);
	DOREPLIFETIME_WITH_PARAMS_FAST(AUWCharacter, CharacterDisplayName, PushParams);
	// Health and Stamina are NOT replicated as structs — GAS attributes handle network sync.
	// Clients receive GAS attribute OnRep → UpdateMetricFromGAS → metric struct updated.
	DOREPLIFETIME_WITH_PARAMS_FAST(AUWCharacter, CharacterLifeState, PushParams);
	DOREPLIFETIME_WITH_PARAMS_FAST(AUWCharacter, CustomMetrics, PushParams);
	DOREPLIFETIME_WITH_PARAMS_FAST(AUWCharacter, MeshMode, PushParams);

	DOREPLIFETIME_WITH_PARAMS_FAST(AUWCharacter, bIsSwimming, PushParams);
	DOREPLIFETIME_WITH_PARAMS_FAST(AUWCharacter, bIsUnderwater, PushParams);

	FDoRepLifetimeParams OwnerOnlyPush;
	OwnerOnlyPush.bIsPushBased = true;
	OwnerOnlyPush.Condition = COND_OwnerOnly;
	DOREPLIFETIME_WITH_PARAMS_FAST(AUWCharacter, ActiveModifiers, OwnerOnlyPush);
}

// ========== Metrics ==========

FUWCharacterMetric AUWCharacter::GetMetric(FName MetricName) const
{
	if (const FUWCharacterMetric* Metric = FindMetric(MetricName))
	{
		return *Metric;
	}
	return FUWCharacterMetric();
}

float AUWCharacter::GetMetricValue(FName MetricName) const
{
	if (const FUWCharacterMetric* Metric = FindMetric(MetricName))
	{
		return Metric->CurrentValue;
	}
	return 0.0f;
}

float AUWCharacter::GetMetricPercent(FName MetricName) const
{
	if (const FUWCharacterMetric* Metric = FindMetric(MetricName))
	{
		return Metric->GetPercent();
	}
	return 0.0f;
}

void AUWCharacter::ModifyMetric(FName MetricName, float Delta, AActor* Causer, bool bIsDamage)
{
	// Guard: GAS-managed metrics are read-only via ModifyMetric
	if (GASManagedMetrics.Contains(MetricName))
	{
		UE_LOG(LogUWCharacter, Warning,
			TEXT("ModifyMetric called on GAS-managed metric '%s'. Use GameplayEffects instead."),
			*MetricName.ToString());
		return;
	}

	if (!HasAuthority())
	{
		Server_ModifyMetric(MetricName, Delta, Causer, bIsDamage);
		return;
	}

	// Reject health modifications on dead characters
	if (MetricName == FName("Health") && IsDead())
	{
		return;
	}

	// Reject damage on dying characters (allow heals during Dying for "second wind" mechanics)
	if (bIsDamage && IsDying())
	{
		return;
	}

	if (FUWCharacterMetric* Metric = FindMetricMutable(MetricName))
	{
		Internal_ModifyMetric(*Metric, Delta, Causer, bIsDamage);
	}
}

void AUWCharacter::SetMetricValue(FName MetricName, float NewValue, AActor* Causer)
{
	if (FUWCharacterMetric* Metric = FindMetricMutable(MetricName))
	{
		const float Delta = NewValue - Metric->CurrentValue;
		Internal_ModifyMetric(*Metric, Delta, Causer, false);
	}
}

void AUWCharacter::ForceSetMetric(FName MetricName, float NewValue)
{
	FUWCharacterMetric* Metric = FindMetricMutable(MetricName);
	if (!Metric)
	{
		return;
	}

	const float OldValue = Metric->CurrentValue;
	Metric->CurrentValue = FMath::Clamp(NewValue, Metric->MinValue, Metric->MaxValue);

	if (!FMath::IsNearlyEqual(OldValue, Metric->CurrentValue))
	{
		FUWMetricChangeInfo ChangeInfo;
		ChangeInfo.MetricName = MetricName;
		ChangeInfo.OldValue = OldValue;
		ChangeInfo.NewValue = Metric->CurrentValue;
		ChangeInfo.Delta = Metric->CurrentValue - OldValue;
		OnMetricChanged.Broadcast(this, ChangeInfo);
		K2_OnMetricChanged(ChangeInfo);

		if (MetricName == FName("Health") && Metric->IsEmpty())
		{
			HandleDeath(nullptr); // GAS-driven death, no specific killer actor
		}
	}
}

void AUWCharacter::MarkMetricAsGASManaged(FName MetricName)
{
	GASManagedMetrics.Add(MetricName);
}

void AUWCharacter::Internal_ModifyMetric(FUWCharacterMetric& Metric, float Delta, AActor* Causer, bool bIsDamage)
{
	const float OldValue = Metric.CurrentValue;
	Metric.CurrentValue = FMath::Clamp(Metric.CurrentValue + Delta, Metric.MinValue, Metric.MaxValue);

	if (!FMath::IsNearlyEqual(OldValue, Metric.CurrentValue))
	{
		// Reset regen delay on damage
		if (bIsDamage && Delta < 0.0f && Metric.RegenDelay > 0.0f)
		{
			RegenDelayTimers.Add(Metric.MetricName, Metric.RegenDelay);
		}

		// Sync to GAS attributes so they never drift from metrics
		SyncMetricToGAS(Metric);

		// Fire events
		FUWMetricChangeInfo ChangeInfo;
		ChangeInfo.MetricName = Metric.MetricName;
		ChangeInfo.OldValue = OldValue;
		ChangeInfo.NewValue = Metric.CurrentValue;
		ChangeInfo.Delta = Metric.CurrentValue - OldValue;
		ChangeInfo.Causer = Causer;
		ChangeInfo.bWasDamage = bIsDamage;

		OnMetricChanged.Broadcast(this, ChangeInfo);
		K2_OnMetricChanged(ChangeInfo);

		UE_LOG(LogUWCharacter, Verbose, TEXT("UWCharacter %s: Metric %s changed %.1f -> %.1f (delta: %.1f)"),
			*GetName(), *Metric.MetricName.ToString(), OldValue, Metric.CurrentValue, Delta);

		// Check for death
		if (Metric.MetricName == Health.MetricName && Metric.IsEmpty() && IsAlive())
		{
			HandleDeath(Causer);
		}
	}
}

const FUWCharacterMetric* AUWCharacter::FindMetric(FName MetricName) const
{
	if (MetricName == Health.MetricName || MetricName == FName("Health"))
	{
		return &Health;
	}
	if (MetricName == Stamina.MetricName || MetricName == FName("Stamina"))
	{
		return &Stamina;
	}

	for (const FUWCharacterMetric& Metric : CustomMetrics)
	{
		if (Metric.MetricName == MetricName)
		{
			return &Metric;
		}
	}

	return nullptr;
}

FUWCharacterMetric* AUWCharacter::FindMetricMutable(FName MetricName)
{
	return const_cast<FUWCharacterMetric*>(FindMetric(MetricName));
}

void AUWCharacter::UpdateMetricRegeneration(float DeltaTime)
{
	// Update regen delay timers
	TArray<FName> CompletedDelays;
	for (auto& Pair : RegenDelayTimers)
	{
		Pair.Value -= DeltaTime;
		if (Pair.Value <= 0.0f)
		{
			CompletedDelays.Add(Pair.Key);
		}
	}
	for (const FName& Name : CompletedDelays)
	{
		RegenDelayTimers.Remove(Name);
	}

	// Regenerate metrics
	auto RegenMetric = [this, DeltaTime](FUWCharacterMetric& Metric)
	{
		if (Metric.RegenRate > 0.0f && !Metric.IsFull())
		{
			if (!RegenDelayTimers.Contains(Metric.MetricName))
			{
				const float RegenAmount = Metric.RegenRate * DeltaTime;
				Internal_ModifyMetric(Metric, RegenAmount, nullptr, false);
			}
		}
	};

	RegenMetric(Health);
	RegenMetric(Stamina);
	for (FUWCharacterMetric& Metric : CustomMetrics)
	{
		RegenMetric(Metric);
	}
}

// ========== Death ==========

void AUWCharacter::Kill(AActor* Killer)
{
	if (!HasAuthority()) return;  // Kill is server-only, no client RPC

	if (!IsAlive())
	{
		return;
	}

	Health.CurrentValue = 0.0f;
	SyncMetricToGAS(Health);
	HandleDeath(Killer);
}

void AUWCharacter::HandleDeath(AActor* Killer)
{
	UW_SET_REPLICATED(AUWCharacter, this, CharacterLifeState, UWTags::State_Character_Dying);

	// Start ragdoll via ALS
	StartRagdolling();

	// Build death context from killer info
	FUWDeathContext DeathContext;
	DeathContext.Killer = Killer;
	DeathContext.FinalDamage = 0.0f; // Could be set from last damage event

	OnDeath.Broadcast(this, DeathContext);
	K2_OnDeath(DeathContext);

	UE_LOG(LogUWCharacter, Log, TEXT("UWCharacter %s: Died (killer: %s)"),
		*GetName(), Killer ? *Killer->GetName() : TEXT("None"));

	// Defer to Dead state to allow Dying animations/effects
	FTimerHandle DyingTimerHandle;
	GetWorld()->GetTimerManager().SetTimer(DyingTimerHandle, [this]()
	{
		if (IsDying())
		{
			UW_SET_REPLICATED(AUWCharacter, this, CharacterLifeState, UWTags::State_Character_Dead);

			// Auto respawn if configured
			if (RespawnDelay >= 0.0f)
			{
				GetWorld()->GetTimerManager().SetTimer(RespawnTimerHandle,
					this, &AUWCharacter::StartRespawn, RespawnDelay, false);
			}
		}
	}, DyingDuration, false);
}

void AUWCharacter::StartRespawn()
{
	if (!IsDead())
	{
		return;
	}

	UW_SET_REPLICATED(AUWCharacter, this, CharacterLifeState, UWTags::State_Character_Respawning);

	// Stop ragdoll
	StopRagdolling();

	UE_LOG(LogUWCharacter, Verbose, TEXT("UWCharacter %s: Starting respawn"), *GetName());
}

void AUWCharacter::FinishRespawn()
{
	if (CharacterLifeState != UWTags::State_Character_Respawning)
	{
		return;
	}

	// Reset health
	Health.CurrentValue = Health.MaxValue;
	Stamina.CurrentValue = Stamina.MaxValue;

	// Reset custom metrics
	for (FUWCharacterMetric& Metric : CustomMetrics)
	{
		Metric.CurrentValue = Metric.MaxValue;
	}
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWCharacter, CustomMetrics, this);

	// Clear modifiers
	ActiveModifiers.Empty();
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWCharacter, ActiveModifiers, this);
	RegenDelayTimers.Empty();

	// Sync reset values to GAS
	SyncMetricToGAS(Health);
	SyncMetricToGAS(Stamina);

	UW_SET_REPLICATED(AUWCharacter, this, CharacterLifeState, UWTags::State_Character_Alive);

	K2_OnRespawn();

	UE_LOG(LogUWCharacter, Log, TEXT("UWCharacter %s: Respawned"), *GetName());
}

// ========== Modifiers ==========

void AUWCharacter::ApplyModifier(const FUWActiveModifier& Modifier)
{
	if (!HasAuthority())
	{
		Server_ApplyModifier(Modifier);
		return;
	}

	// Check for existing modifier with same ID
	for (FUWActiveModifier& Existing : ActiveModifiers)
	{
		if (Existing.ModifierID == Modifier.ModifierID)
		{
			// Enforce max stack count
			if (Existing.MaxStackCount > 0 && Existing.StackCount >= Existing.MaxStackCount)
			{
				return; // At max stacks
			}

			// Stack or refresh
			Existing.StackCount++;
			if (Modifier.TimeRemaining > 0.0f)
			{
				Existing.TimeRemaining = FMath::Max(Existing.TimeRemaining, Modifier.TimeRemaining);
			}

			OnModifierApplied.Broadcast(this, Existing);
			K2_OnModifierApplied(Existing);
			return;
		}
	}

	ActiveModifiers.Add(Modifier);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWCharacter, ActiveModifiers, this);

	OnModifierApplied.Broadcast(this, Modifier);
	K2_OnModifierApplied(Modifier);

	UE_LOG(LogUWCharacter, Verbose, TEXT("UWCharacter %s: Modifier %s applied"),
		*GetName(), *Modifier.ModifierID.ToString());
}

void AUWCharacter::RemoveModifier(FName ModifierID)
{
	if (!HasAuthority())
	{
		Server_RemoveModifier(ModifierID);
		return;
	}

	for (int32 i = ActiveModifiers.Num() - 1; i >= 0; i--)
	{
		if (ActiveModifiers[i].ModifierID == ModifierID)
		{
			FUWActiveModifier Removed = ActiveModifiers[i];
			ActiveModifiers.RemoveAt(i);
			MARK_PROPERTY_DIRTY_FROM_NAME(AUWCharacter, ActiveModifiers, this);

			OnModifierRemoved.Broadcast(this, Removed);
			K2_OnModifierRemoved(Removed);

			UE_LOG(LogUWCharacter, Verbose, TEXT("UWCharacter %s: Modifier %s removed"),
				*GetName(), *ModifierID.ToString());
			return;
		}
	}
}

void AUWCharacter::RemoveModifiersFromSource(AActor* Source)
{
	for (int32 i = ActiveModifiers.Num() - 1; i >= 0; i--)
	{
		if (ActiveModifiers[i].Source.Get() == Source)
		{
			FUWActiveModifier Removed = ActiveModifiers[i];
			ActiveModifiers.RemoveAt(i);
			MARK_PROPERTY_DIRTY_FROM_NAME(AUWCharacter, ActiveModifiers, this);

			OnModifierRemoved.Broadcast(this, Removed);
			K2_OnModifierRemoved(Removed);
		}
	}
}

bool AUWCharacter::HasModifierWithTag(FGameplayTag Tag) const
{
	for (const FUWActiveModifier& Modifier : ActiveModifiers)
	{
		if (Modifier.ModifierTags.HasTag(Tag))
		{
			return true;
		}
	}
	return false;
}

float AUWCharacter::GetTotalModifierValue(FName MetricName) const
{
	float AdditiveSum = 0.0f;
	float MultiplicativeProduct = 1.0f;
	float OverrideValue = 0.0f;
	int32 HighestOverridePriority = INT_MIN;
	bool bHasOverride = false;

	for (const FUWActiveModifier& Mod : ActiveModifiers)
	{
		if (Mod.AffectedMetric != MetricName) continue;

		// Check conditional tags
		if (Mod.ConditionalTags.Num() > 0)
		{
			FGameplayTagContainer OwnedTags;
			GetOwnedGameplayTags(OwnedTags);
			if (!OwnedTags.HasAll(Mod.ConditionalTags)) continue;
		}

		switch (Mod.Operation)
		{
		case EUWModifierOp::Additive:
			AdditiveSum += Mod.ModifierValue * Mod.StackCount;
			break;
		case EUWModifierOp::Multiplicative:
			MultiplicativeProduct *= FMath::Pow(Mod.ModifierValue, Mod.StackCount);
			break;
		case EUWModifierOp::Override:
			if (Mod.Priority > HighestOverridePriority)
			{
				HighestOverridePriority = Mod.Priority;
				OverrideValue = Mod.ModifierValue;
				bHasOverride = true;
			}
			break;
		}
	}

	if (bHasOverride) return OverrideValue;
	return AdditiveSum * MultiplicativeProduct;
}

void AUWCharacter::UpdateModifiers(float DeltaTime)
{
	for (int32 i = ActiveModifiers.Num() - 1; i >= 0; i--)
	{
		FUWActiveModifier& Modifier = ActiveModifiers[i];

		// Tick down duration
		if (Modifier.TimeRemaining > 0.0f)
		{
			Modifier.TimeRemaining -= DeltaTime;

			if (Modifier.TimeRemaining <= 0.0f)
			{
				FUWActiveModifier Removed = Modifier;
				ActiveModifiers.RemoveAt(i);

				OnModifierRemoved.Broadcast(this, Removed);
				K2_OnModifierRemoved(Removed);

				UE_LOG(LogUWCharacter, Verbose, TEXT("UWCharacter %s: Modifier %s expired"),
					*GetName(), *Removed.ModifierID.ToString());
			}
		}
	}
}

// ========== Interactions ==========

bool AUWCharacter::CanInteract() const
{
	return IsAlive() && InteractionCapability == EUWInteractionCapability::Full;
}

bool AUWCharacter::TryInteract()
{
	if (!CanInteract())
	{
		return false;
	}

	if (AUWInteraction* Interaction = FocusedInteraction.Get())
	{
		APlayerController* PC = Cast<APlayerController>(GetController());
		return Interaction->StartInteraction(PC);
	}

	return false;
}

AUWInteraction* AUWCharacter::FindNearestInteraction()
{
	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AUWInteraction::StaticClass(), FoundActors);

	AUWInteraction* Nearest = nullptr;
	float NearestDist = InteractionRange;

	const FVector MyLocation = GetActorLocation();

	for (AActor* Actor : FoundActors)
	{
		if (AUWInteraction* Interaction = Cast<AUWInteraction>(Actor))
		{
			const float Dist = FVector::Distance(MyLocation, Interaction->GetActorLocation());
			if (Dist < NearestDist)
			{
				NearestDist = Dist;
				Nearest = Interaction;
			}
		}
	}

	return Nearest;
}

void AUWCharacter::UpdateInteractionFocus()
{
	FocusedInteraction = FindNearestInteraction();
}

// ========== Damage ==========

float AUWCharacter::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	if (ActualDamage > 0.0f && IsAlive())
	{
		ModifyMetric(FName("Health"), -ActualDamage, DamageCauser, true);

		// Compute hit location from damage event
		FVector HitLocation = GetActorLocation();
		if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
		{
			HitLocation = static_cast<const FPointDamageEvent&>(DamageEvent).HitInfo.ImpactPoint;
		}

		// Choose event tag based on damage severity
		FGameplayTag EventTag;
		if (!IsAlive())
		{
			EventTag = FGameplayTag::RequestGameplayTag(FName("UW.Event.Kill"), false);
		}
		else if (ActualDamage > 50.0f)
		{
			EventTag = FGameplayTag::RequestGameplayTag(FName("UW.Event.HeavyHit"), false);
		}
		else
		{
			EventTag = FGameplayTag::RequestGameplayTag(FName("UW.Event.Hit"), false);
		}

		// Broadcast game-juice feedback via delegate (UUWFeedbackSubsystem subscribes from UWGameplay)
		if (EventTag.IsValid())
		{
			AActor* InstigatorActor = EventInstigator ? EventInstigator->GetPawn() : DamageCauser;
			FUWCoreDelegates::OnGameFeedbackRequested.Broadcast(EventTag, InstigatorActor, this, HitLocation);
		}

		// Broadcast damage visual feedback via delegate (UUWDamageFeedbackComponent subscribes from UWCombat)
		{
			FUWDamageContext Context;
			Context.Instigator = EventInstigator ? EventInstigator->GetPawn() : nullptr;
			Context.DamageCauser = DamageCauser;
			Context.BaseDamage = ActualDamage;
			Context.HitLocation = HitLocation;
			if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
			{
				Context.HitBone = static_cast<const FPointDamageEvent&>(DamageEvent).HitInfo.BoneName;
			}
			FUWCoreDelegates::OnDamageVisualRequested.Broadcast(this, ActualDamage, Context);
		}
	}

	return ActualDamage;
}

// ========== Replication ==========

void AUWCharacter::OnRep_CharacterLifeState()
{
	// Handle life state change on client
	if (IsDead())
	{
		StartRagdolling();
	}
	else if (CharacterLifeState == UWTags::State_Character_Respawning)
	{
		StopRagdolling();
	}
}

void AUWCharacter::SetCharacterLifeState(FGameplayTag NewState)
{
	if (HasAuthority())
	{
		UW_SET_REPLICATED(AUWCharacter, this, CharacterLifeState, NewState);
	}
}

void AUWCharacter::OnRep_CustomMetrics()
{
	OnCustomMetricsReplicated.Broadcast();
}

void AUWCharacter::OnRep_ActiveModifiers()
{
	OnActiveModifiersReplicated.Broadcast();
}

// ========== Server RPCs ==========

bool AUWCharacter::Server_ModifyMetric_Validate(FName MetricName, float Delta, AActor* Causer, bool bIsDamage)
{
	return FMath::Abs(Delta) < 10000.0f;
}

void AUWCharacter::Server_ModifyMetric_Implementation(FName MetricName, float Delta, AActor* Causer, bool bIsDamage)
{
	ModifyMetric(MetricName, Delta, Causer, bIsDamage);
}

bool AUWCharacter::Server_ApplyModifier_Validate(const FUWActiveModifier& Modifier)
{
	return Modifier.StackCount >= 0 && Modifier.StackCount < 100;
}

void AUWCharacter::Server_ApplyModifier_Implementation(const FUWActiveModifier& Modifier)
{
	ApplyModifier(Modifier);
}

bool AUWCharacter::Server_RemoveModifier_Validate(FName ModifierID)
{
	return !ModifierID.IsNone();
}

void AUWCharacter::Server_RemoveModifier_Implementation(FName ModifierID)
{
	RemoveModifier(ModifierID);
}

// ========== GAS Sync ==========

void AUWCharacter::SyncMetricToGAS(const FUWCharacterMetric& Metric)
{
	if (!AbilitySystemComponent || !AttributeSet)
	{
		return;
	}

	if (Metric.MetricName == Health.MetricName)
	{
		AbilitySystemComponent->SetNumericAttributeBase(UUWAttributeSet::GetHealthAttribute(), Metric.CurrentValue);
		AbilitySystemComponent->SetNumericAttributeBase(UUWAttributeSet::GetMaxHealthAttribute(), Metric.MaxValue);
	}
	else if (Metric.MetricName == Stamina.MetricName)
	{
		AbilitySystemComponent->SetNumericAttributeBase(UUWAttributeSet::GetStaminaAttribute(), Metric.CurrentValue);
		AbilitySystemComponent->SetNumericAttributeBase(UUWAttributeSet::GetMaxStaminaAttribute(), Metric.MaxValue);
	}
}

void AUWCharacter::UpdateMetricFromGAS(const FGameplayAttribute& Attr, float NewValue)
{
	// If AttributeSyncBridge is active, it handles GAS->Metric sync via ForceSetMetric
	if (AttributeSyncBridge)
	{
		return;
	}

	// Fallback: direct sync (legacy path for characters without bridge)
	FUWCharacterMetric* Metric = nullptr;
	bool bIsMaxAttribute = false;

	if (Attr == UUWAttributeSet::GetHealthAttribute())
	{
		Metric = &Health;
	}
	else if (Attr == UUWAttributeSet::GetMaxHealthAttribute())
	{
		Metric = &Health;
		bIsMaxAttribute = true;
	}
	else if (Attr == UUWAttributeSet::GetStaminaAttribute())
	{
		Metric = &Stamina;
	}
	else if (Attr == UUWAttributeSet::GetMaxStaminaAttribute())
	{
		Metric = &Stamina;
		bIsMaxAttribute = true;
	}

	if (!Metric)
	{
		return;
	}

	if (bIsMaxAttribute)
	{
		Metric->MaxValue = NewValue;
	}
	else
	{
		const float OldValue = Metric->CurrentValue;
		Metric->CurrentValue = NewValue;

		if (!FMath::IsNearlyEqual(OldValue, NewValue))
		{
			FUWMetricChangeInfo ChangeInfo;
			ChangeInfo.MetricName = Metric->MetricName;
			ChangeInfo.OldValue = OldValue;
			ChangeInfo.NewValue = NewValue;
			ChangeInfo.Delta = NewValue - OldValue;

			OnMetricChanged.Broadcast(this, ChangeInfo);
			K2_OnMetricChanged(ChangeInfo);

			// Check for death (server only — client gets death via CharacterLifeState replication)
			if (HasAuthority() && Metric->MetricName == Health.MetricName && Metric->IsEmpty() && IsAlive())
			{
				HandleDeath(nullptr);
			}
		}
	}
}

// ========== ALSXT Interface Overrides ==========

void AUWCharacter::OnActorAttackCollision_Implementation(FAttackDoubleHitResult Hit)
{
	// No-op: UWCombat handles damage independently.
}

FAlsxtDamageResult AUWCharacter::CalculateActualDamage_Implementation(FAttackDoubleHitResult Hit)
{
	return FAlsxtDamageResult();
}

void AUWCharacter::AddCollisionImpulse_Implementation(FVector NewImpulse)
{
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		CMC->AddImpulse(NewImpulse, true);
	}
}

FGameplayTag AUWCharacter::GetCurrentStatusTag() const
{
	const float Pct = GetHealthPercent();
	if (Pct > 0.75f) return FGameplayTag::RequestGameplayTag(FName("UW.State.Character.Healthy"));
	if (Pct > 0.25f) return FGameplayTag::RequestGameplayTag(FName("UW.State.Character.Injured"));
	return FGameplayTag::RequestGameplayTag(FName("UW.State.Character.Critical"));
}

FGameplayTag AUWCharacter::GetStaminaLevelTag() const
{
	const float Pct = GetStaminaPercent();
	if (Pct > 0.5f) return FGameplayTag::RequestGameplayTag(FName("UW.State.Character.Stamina.Full"));
	if (Pct > 0.1f) return FGameplayTag::RequestGameplayTag(FName("UW.State.Character.Stamina.Low"));
	return FGameplayTag::RequestGameplayTag(FName("UW.State.Character.Stamina.Exhausted"));
}

// ========== Swimming ==========

void AUWCharacter::EnterWater(AActor* WaterVolume, float WaterSwimSpeed, float WaterOxygenDrainRate)
{
	if (!WaterVolume)
	{
		return;
	}

	CurrentWaterVolume = WaterVolume;
	CachedWaterSwimSpeed = WaterSwimSpeed;
	CachedWaterOxygenDrainRate = WaterOxygenDrainRate;

	if (HasAuthority())
	{
		UW_SET_REPLICATED(AUWCharacter, this, bIsSwimming, true);
	}

	// Apply swim speed from water volume with character multiplier
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxSwimSpeed = WaterSwimSpeed * SwimSpeedMultiplier;
	}

	K2_OnEnteredWater(WaterVolume);

	UE_LOG(LogUWCharacter, Verbose, TEXT("UWCharacter %s: Entered water volume %s"),
		*GetName(), *WaterVolume->GetName());
}

void AUWCharacter::ExitWater()
{
	AActor* PreviousWater = CurrentWaterVolume.Get();
	CurrentWaterVolume.Reset();

	if (HasAuthority())
	{
		UW_SET_REPLICATED(AUWCharacter, this, bIsSwimming, false);
		UW_SET_REPLICATED(AUWCharacter, this, bIsUnderwater, false);
	}

	K2_OnExitedWater();

	UE_LOG(LogUWCharacter, Verbose, TEXT("UWCharacter %s: Exited water volume %s"),
		*GetName(), PreviousWater ? *PreviousWater->GetName() : TEXT("None"));
}

void AUWCharacter::SetIsUnderwater(bool bNewUnderwater)
{
	if (bIsUnderwater == bNewUnderwater)
	{
		return;
	}

	if (HasAuthority())
	{
		UW_SET_REPLICATED(AUWCharacter, this, bIsUnderwater, bNewUnderwater);
	}

	if (bNewUnderwater)
	{
		K2_OnSubmerged();
	}
	else
	{
		K2_OnSurfaced();
	}
}

float AUWCharacter::GetSwimSpeed() const
{
	return CachedWaterSwimSpeed * SwimSpeedMultiplier;
}

void AUWCharacter::UpdateSwimming(float DeltaTime)
{
	if (!bIsSwimming || !HasAuthority())
	{
		return;
	}

	// Handle oxygen drain/recovery via UWSurvivalStatsComponent (accessed via runtime class lookup
	// to avoid circular module dependency between UWCharacter and UWGameplay)
	static UClass* SurvivalStatsClass = nullptr;
	if (!SurvivalStatsClass)
	{
		SurvivalStatsClass = StaticLoadClass(UActorComponent::StaticClass(), nullptr,
			TEXT("/Script/UWGameplay.UWSurvivalStatsComponent"));
	}

	if (!SurvivalStatsClass)
	{
		return;
	}

	UActorComponent* SurvivalComp = GetComponentByClass(SurvivalStatsClass);
	if (!SurvivalComp)
	{
		return;
	}

	if (bIsUnderwater)
	{
		// Drain oxygen when underwater using cached rate from water volume
		static UFunction* DrainFunc = nullptr;
		if (!DrainFunc)
		{
			DrainFunc = SurvivalStatsClass->FindFunctionByName(FName("DrainOxygen"));
		}
		if (DrainFunc)
		{
			struct { float Amount; } Params;
			Params.Amount = CachedWaterOxygenDrainRate * DeltaTime;
			SurvivalComp->ProcessEvent(DrainFunc, &Params);
		}
	}
	else
	{
		// Recover oxygen when at the surface (even while swimming)
		// Read OxygenRecoveryRate property from the component
		float RecoveryRate = 10.0f;
		if (FFloatProperty* RecoveryRateProp = CastField<FFloatProperty>(
			SurvivalStatsClass->FindPropertyByName(FName("OxygenRecoveryRate"))))
		{
			RecoveryRate = RecoveryRateProp->GetPropertyValue_InContainer(SurvivalComp);
		}

		static UFunction* RecoverFunc = nullptr;
		if (!RecoverFunc)
		{
			RecoverFunc = SurvivalStatsClass->FindFunctionByName(FName("RecoverOxygen"));
		}
		if (RecoverFunc)
		{
			struct { float Amount; } Params;
			Params.Amount = RecoveryRate * DeltaTime;
			SurvivalComp->ProcessEvent(RecoverFunc, &Params);
		}
	}
}

bool AUWCharacter::HasOxygenSystem() const
{
	static UClass* SurvivalStatsClass = nullptr;
	if (!SurvivalStatsClass)
	{
		SurvivalStatsClass = StaticLoadClass(UActorComponent::StaticClass(), nullptr,
			TEXT("/Script/UWGameplay.UWSurvivalStatsComponent"));
	}

	if (SurvivalStatsClass)
	{
		return GetComponentByClass(SurvivalStatsClass) != nullptr;
	}
	return false;
}

void AUWCharacter::OnRep_bIsSwimming()
{
	// Client-side: swimming state has replicated from server
	if (bIsSwimming)
	{
		UE_LOG(LogUWCharacter, Verbose, TEXT("UWCharacter %s: OnRep swimming started"), *GetName());
	}
	else
	{
		UE_LOG(LogUWCharacter, Verbose, TEXT("UWCharacter %s: OnRep swimming ended"), *GetName());
	}
}

void AUWCharacter::OnRep_bIsUnderwater()
{
	// Client-side: underwater state has replicated from server
	if (bIsUnderwater)
	{
		K2_OnSubmerged();
	}
	else
	{
		K2_OnSurfaced();
	}
}

// ========== VRM Dual-Mode ==========

void AUWCharacter::OnRep_MeshMode()
{
	SetupMeshMode();
}

void AUWCharacter::SetupMeshMode()
{
	if (MeshMode == EUWCharacterMeshMode::VRM)
	{
		if (!VRMMesh.IsNull())
		{
			if (USkeletalMesh* LoadedMesh = VRMMesh.LoadSynchronous())
			{
				GetMesh()->SetSkeletalMeshAsset(LoadedMesh);
			}
		}
	}
}

// ========== Subsystem ==========

UUWSubsystem* AUWCharacter::GetSubsystem()
{
	if (!CachedSubsystem)
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			CachedSubsystem = GI->GetSubsystem<UUWSubsystem>();
		}
	}
	return CachedSubsystem;
}
