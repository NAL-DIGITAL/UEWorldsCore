// Copyright NALWorlds Team. All Rights Reserved.

#include "Effects/UWStatusEffectVisualComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "GameplayEffect.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Combat/UWAbilityTags.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWStatusEffects, Log, All);

// ============================================================================
// Construction
// ============================================================================

UUWStatusEffectVisualComponent::UUWStatusEffectVisualComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(false);
}

// ============================================================================
// Lifecycle
// ============================================================================

void UUWStatusEffectVisualComponent::BeginPlay()
{
	Super::BeginPlay();

	if (EffectConfigs.Num() == 0)
	{
		PopulateDefaultConfigs();
	}

	BindToASC();
}

void UUWStatusEffectVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Restore everything before teardown
	UnbindFromASC();
	ClearAllEffects();

	Super::EndPlay(EndPlayReason);
}

void UUWStatusEffectVisualComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (ActiveEffectDurations.Num() == 0)
	{
		SetComponentTickEnabled(false);
		return;
	}

	PulseTimeAccumulator += DeltaTime;

	// Update durations, collect expired effects
	TArray<EUWStatusEffectVisual> ExpiredEffects;

	for (auto It = ActiveEffectDurations.CreateIterator(); It; ++It)
	{
		if (It->Value > 0.0f)
		{
			It->Value -= DeltaTime;
			if (It->Value <= 0.0f)
			{
				ExpiredEffects.Add(It->Key);
			}
		}
		// -1 = indefinite, skip
	}

	// Remove expired effects
	for (const EUWStatusEffectVisual Expired : ExpiredEffects)
	{
		RemoveVisualsForEffect(Expired);
		ActiveEffectDurations.Remove(Expired);

		UE_LOG(LogUWStatusEffects, Verbose, TEXT("Effect %d expired on %s"),
			static_cast<int32>(Expired), *GetOwner()->GetName());

		OnEffectExpired.Broadcast(Expired);
		OnEffectRemoved.Broadcast(Expired);
	}

	if (ExpiredEffects.Num() > 0)
	{
		RecomputeBlendedVisuals();
	}

	// Update pulsing for active effects
	bool bAnyPulsing = false;
	for (const auto& Pair : ActiveEffectDurations)
	{
		const FUWStatusEffectVisualConfig* Config = FindConfig(Pair.Key);
		if (Config && Config->bPulsing)
		{
			bAnyPulsing = true;
			break;
		}
	}

	if (bAnyPulsing)
	{
		// Recompute tint with pulse modulation
		FLinearColor BlendedTint = FLinearColor::Black;
		float BlendedIntensity = 0.0f;
		FLinearColor BlendedEmissive = FLinearColor::Black;
		float BlendedEmissiveIntensity = 0.0f;
		float BlendedDissolve = 0.0f;
		FName ParamName = FName("StatusTint");

		for (const auto& Pair : ActiveEffectDurations)
		{
			const FUWStatusEffectVisualConfig* Config = FindConfig(Pair.Key);
			if (!Config || (Config->BodyTintIntensity <= 0.0f && Config->EmissiveIntensity <= 0.0f && Config->DissolveAmount <= 0.0f))
			{
				continue;
			}

			float PulseScale = 1.0f;
			if (Config->bPulsing && Config->PulseFrequency > 0.0f)
			{
				// Oscillate between 0.3 and 1.0 for a visible but not disappearing pulse
				PulseScale = 0.65f + 0.35f * FMath::Sin(PulseTimeAccumulator * Config->PulseFrequency * 2.0f * UE_PI);
			}

			BlendedTint += Config->BodyTint * Config->BodyTintIntensity * PulseScale;
			BlendedIntensity += Config->BodyTintIntensity * PulseScale;
			BlendedEmissive += Config->EmissiveColor * Config->EmissiveIntensity * PulseScale;
			BlendedEmissiveIntensity += Config->EmissiveIntensity * PulseScale;
			BlendedDissolve = FMath::Max(BlendedDissolve, Config->DissolveAmount * PulseScale);
			ParamName = Config->MaterialParameterName;
		}

		// Normalize blended tint
		if (BlendedIntensity > 1.0f)
		{
			BlendedTint /= BlendedIntensity;
			BlendedIntensity = FMath::Min(BlendedIntensity, 1.0f);
		}

		if (BlendedIntensity > 0.0f || BlendedEmissiveIntensity > 0.0f || BlendedDissolve > 0.0f)
		{
			ApplyBodyTint(BlendedTint, BlendedIntensity, BlendedEmissive, BlendedEmissiveIntensity, ParamName, BlendedDissolve);
		}
	}

	// Disable tick if no more active effects
	if (ActiveEffectDurations.Num() == 0)
	{
		SetComponentTickEnabled(false);
	}
}

// ============================================================================
// Public API
// ============================================================================

void UUWStatusEffectVisualComponent::ApplyEffect(EUWStatusEffectVisual Effect, float Duration)
{
	if (Effect == EUWStatusEffectVisual::None)
	{
		return;
	}

	const FUWStatusEffectVisualConfig* Config = FindConfig(Effect);
	if (!Config)
	{
		UE_LOG(LogUWStatusEffects, Warning, TEXT("No config found for effect %d on %s"),
			static_cast<int32>(Effect), *GetOwner()->GetName());
		return;
	}

	const bool bWasActive = ActiveEffectDurations.Contains(Effect);

	// Update or add the duration
	ActiveEffectDurations.Add(Effect, Duration);

	if (!bWasActive)
	{
		ApplyVisualsForEffect(Effect, *Config);
		RecomputeBlendedVisuals();

		UE_LOG(LogUWStatusEffects, Log, TEXT("Applied effect %d (duration=%.1f) to %s"),
			static_cast<int32>(Effect), Duration, *GetOwner()->GetName());

		OnEffectApplied.Broadcast(Effect);
	}

	// Enable tick for duration tracking and pulsing
	SetComponentTickEnabled(true);
}

void UUWStatusEffectVisualComponent::RemoveEffect(EUWStatusEffectVisual Effect)
{
	if (!ActiveEffectDurations.Contains(Effect))
	{
		return;
	}

	RemoveVisualsForEffect(Effect);
	ActiveEffectDurations.Remove(Effect);
	RecomputeBlendedVisuals();

	UE_LOG(LogUWStatusEffects, Log, TEXT("Removed effect %d from %s"),
		static_cast<int32>(Effect), *GetOwner()->GetName());

	OnEffectRemoved.Broadcast(Effect);

	if (ActiveEffectDurations.Num() == 0)
	{
		SetComponentTickEnabled(false);
	}
}

bool UUWStatusEffectVisualComponent::HasEffect(EUWStatusEffectVisual Effect) const
{
	return ActiveEffectDurations.Contains(Effect);
}

TArray<EUWStatusEffectVisual> UUWStatusEffectVisualComponent::GetActiveEffects() const
{
	TArray<EUWStatusEffectVisual> Result;
	ActiveEffectDurations.GetKeys(Result);
	return Result;
}

void UUWStatusEffectVisualComponent::ClearAllEffects()
{
	TArray<EUWStatusEffectVisual> EffectsToRemove;
	ActiveEffectDurations.GetKeys(EffectsToRemove);

	for (const EUWStatusEffectVisual Effect : EffectsToRemove)
	{
		RemoveVisualsForEffect(Effect);
		OnEffectRemoved.Broadcast(Effect);
	}

	ActiveEffectDurations.Empty();

	// Restore materials
	RemoveBodyTint();
	RestoreAnimRate();
	RemovePostProcess();

	SetComponentTickEnabled(false);
}

// ============================================================================
// GAS Integration
// ============================================================================

void UUWStatusEffectVisualComponent::OnGameplayEffectApplied(UAbilitySystemComponent* ASC, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle)
{
	if (!ASC)
	{
		return;
	}

	// Check all granted tags against our effect configs
	FGameplayTagContainer GrantedTags;
	Spec.GetAllGrantedTags(GrantedTags);

	for (const FGameplayTag& Tag : GrantedTags)
	{
		const EUWStatusEffectVisual MappedEffect = MapTagToEffect(Tag);
		if (MappedEffect != EUWStatusEffectVisual::None)
		{
			// Get duration from the GAS effect spec (passed in via delegate)
			float Duration = -1.0f;
			const float SpecDuration = Spec.GetDuration();
			if (SpecDuration != FGameplayEffectConstants::INFINITE_DURATION
				&& SpecDuration != FGameplayEffectConstants::INSTANT_APPLICATION
				&& SpecDuration > 0.0f)
			{
				Duration = SpecDuration;
			}

			ApplyEffect(MappedEffect, Duration);
		}
	}
}

void UUWStatusEffectVisualComponent::OnGameplayEffectRemoved(const FActiveGameplayEffect& Effect)
{
	const FGameplayEffectSpec& Spec = Effect.Spec;

	FGameplayTagContainer GrantedTags;
	Spec.GetAllGrantedTags(GrantedTags);

	for (const FGameplayTag& Tag : GrantedTags)
	{
		const EUWStatusEffectVisual MappedEffect = MapTagToEffect(Tag);
		if (MappedEffect != EUWStatusEffectVisual::None)
		{
			RemoveEffect(MappedEffect);
		}
	}
}

// ============================================================================
// Visual Application
// ============================================================================

void UUWStatusEffectVisualComponent::ApplyBodyTint(const FLinearColor& Color, float Intensity, const FLinearColor& Emissive, float EmissiveIntensity, FName ParamName, float Dissolve)
{
	EnsureDynamicMaterials();

	for (UMaterialInstanceDynamic* MID : DynamicMaterials)
	{
		if (!MID)
		{
			continue;
		}

		// Set tint color with intensity baked into alpha
		MID->SetVectorParameterValue(ParamName, FLinearColor(Color.R, Color.G, Color.B, Intensity));

		// Set emissive
		if (EmissiveIntensity > 0.0f)
		{
			MID->SetVectorParameterValue(FName("StatusEmissive"), Emissive * EmissiveIntensity);
		}
		else
		{
			MID->SetVectorParameterValue(FName("StatusEmissive"), FLinearColor::Black);
		}

		// Set dissolve
		MID->SetScalarParameterValue(FName("StatusDissolve"), Dissolve);
	}
}

void UUWStatusEffectVisualComponent::ApplyParticleEffect(EUWStatusEffectVisual Effect, const FUWStatusEffectVisualConfig& Config)
{
	if (Config.ParticleSystem.IsNull())
	{
		return;
	}

	// Remove existing particle for this effect if any
	RemoveParticleEffect(Effect);

	UNiagaraSystem* NiagaraSystem = Config.ParticleSystem.LoadSynchronous();
	if (!NiagaraSystem)
	{
		UE_LOG(LogUWStatusEffects, Warning, TEXT("Failed to load Niagara system for effect %d"), static_cast<int32>(Effect));
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	USceneComponent* AttachParent = Owner->GetRootComponent();
	FName SocketName = Config.ParticleAttachSocket;

	// Try to attach to skeletal mesh socket if specified
	USkeletalMeshComponent* Mesh = GetOwnerMesh();
	if (Mesh && SocketName != NAME_None && Mesh->DoesSocketExist(SocketName))
	{
		AttachParent = Mesh;
	}
	else
	{
		SocketName = NAME_None;
	}

	UNiagaraComponent* NiagaraComp = UNiagaraFunctionLibrary::SpawnSystemAttached(
		NiagaraSystem,
		AttachParent,
		SocketName,
		FVector::ZeroVector,
		FRotator::ZeroRotator,
		EAttachLocation::KeepRelativeOffset,
		false, // bAutoDestroy — we manage lifetime manually
		true,  // bAutoActivate
		ENCPoolMethod::None
	);

	if (NiagaraComp)
	{
		ActiveParticles.Add(Effect, NiagaraComp);
	}
}

void UUWStatusEffectVisualComponent::ApplyPostProcess(const FPostProcessSettings& Settings)
{
	// Post-process is applied via camera component blend
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Only apply for locally controlled pawns
	APawn* OwnerPawn = Cast<APawn>(Owner);
	if (!OwnerPawn || !OwnerPawn->IsLocallyControlled())
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController());
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}

	// Apply via the camera manager's post-process blend system
	// CameraManager provides StartCameraFade for simple effects; for full PP settings,
	// we use a post-process component on the owning actor
	UCameraComponent* CameraComp = Owner->FindComponentByClass<UCameraComponent>();
	if (CameraComp)
	{
		CameraComp->PostProcessSettings = Settings;
		CameraComp->PostProcessBlendWeight = 1.0f;
	}
}

void UUWStatusEffectVisualComponent::ApplyAnimRateScale(float Scale)
{
	USkeletalMeshComponent* Mesh = GetOwnerMesh();
	if (!Mesh)
	{
		return;
	}

	UAnimInstance* AnimInstance = Mesh->GetAnimInstance();
	if (!AnimInstance)
	{
		return;
	}

	if (!bHasStoredOriginalAnimRate)
	{
		OriginalAnimRate = Mesh->GlobalAnimRateScale;
		bHasStoredOriginalAnimRate = true;
	}

	Mesh->GlobalAnimRateScale = Scale;
}

void UUWStatusEffectVisualComponent::PlaySoundLoop(EUWStatusEffectVisual Effect, const FUWStatusEffectVisualConfig& Config)
{
	if (Config.SoundLoop.IsNull())
	{
		return;
	}

	// Remove existing sound for this effect
	RemoveSoundLoop(Effect);

	USoundBase* Sound = Config.SoundLoop.LoadSynchronous();
	if (!Sound)
	{
		UE_LOG(LogUWStatusEffects, Warning, TEXT("Failed to load sound for effect %d"), static_cast<int32>(Effect));
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	UAudioComponent* AudioComp = UGameplayStatics::SpawnSoundAttached(
		Sound,
		Owner->GetRootComponent(),
		NAME_None,
		FVector::ZeroVector,
		EAttachLocation::KeepRelativeOffset,
		true, // bStopWhenAttachedToDestroyed
		1.0f, // VolumeMultiplier
		1.0f, // PitchMultiplier
		0.0f, // StartTime
		nullptr, // Attenuation
		nullptr, // Concurrency
		false  // bAutoDestroy — we manage lifetime
	);

	if (AudioComp)
	{
		AudioComp->bAutoDestroy = false;
		ActiveSounds.Add(Effect, AudioComp);
	}
}

// ============================================================================
// Visual Removal
// ============================================================================

void UUWStatusEffectVisualComponent::RemoveBodyTint()
{
	USkeletalMeshComponent* Mesh = GetOwnerMesh();
	if (!Mesh || OriginalMaterials.Num() == 0)
	{
		return;
	}

	// Restore original materials
	for (int32 i = 0; i < OriginalMaterials.Num(); ++i)
	{
		if (OriginalMaterials[i])
		{
			Mesh->SetMaterial(i, OriginalMaterials[i]);
		}
	}

	DynamicMaterials.Empty();
	OriginalMaterials.Empty();
	bDynamicMaterialsInitialized = false;
}

void UUWStatusEffectVisualComponent::RemoveParticleEffect(EUWStatusEffectVisual Effect)
{
	TObjectPtr<UNiagaraComponent>* Found = ActiveParticles.Find(Effect);
	if (Found && *Found)
	{
		(*Found)->DeactivateImmediate();
		(*Found)->DestroyComponent();
	}
	ActiveParticles.Remove(Effect);
}

void UUWStatusEffectVisualComponent::RemovePostProcess()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	UCameraComponent* CameraComp = Owner->FindComponentByClass<UCameraComponent>();
	if (CameraComp)
	{
		CameraComp->PostProcessBlendWeight = 0.0f;
	}
}

void UUWStatusEffectVisualComponent::RestoreAnimRate()
{
	if (!bHasStoredOriginalAnimRate)
	{
		return;
	}

	USkeletalMeshComponent* Mesh = GetOwnerMesh();
	if (Mesh)
	{
		Mesh->GlobalAnimRateScale = OriginalAnimRate;
	}

	bHasStoredOriginalAnimRate = false;
}

void UUWStatusEffectVisualComponent::RemoveSoundLoop(EUWStatusEffectVisual Effect)
{
	TObjectPtr<UAudioComponent>* Found = ActiveSounds.Find(Effect);
	if (Found && *Found)
	{
		(*Found)->Stop();
		(*Found)->DestroyComponent();
	}
	ActiveSounds.Remove(Effect);
}

// ============================================================================
// Helpers
// ============================================================================

const FUWStatusEffectVisualConfig* UUWStatusEffectVisualComponent::FindConfig(EUWStatusEffectVisual Effect) const
{
	for (const FUWStatusEffectVisualConfig& Config : EffectConfigs)
	{
		if (Config.EffectType == Effect)
		{
			return &Config;
		}
	}
	return nullptr;
}

EUWStatusEffectVisual UUWStatusEffectVisualComponent::MapTagToEffect(const FGameplayTag& Tag) const
{
	for (const FUWStatusEffectVisualConfig& Config : EffectConfigs)
	{
		if (Config.TriggerTag.IsValid() && Tag.MatchesTag(Config.TriggerTag))
		{
			return Config.EffectType;
		}
	}
	return EUWStatusEffectVisual::None;
}

void UUWStatusEffectVisualComponent::EnsureDynamicMaterials()
{
	if (bDynamicMaterialsInitialized)
	{
		return;
	}

	USkeletalMeshComponent* Mesh = GetOwnerMesh();
	if (!Mesh)
	{
		return;
	}

	const int32 NumMaterials = Mesh->GetNumMaterials();
	OriginalMaterials.SetNum(NumMaterials);
	DynamicMaterials.SetNum(NumMaterials);

	for (int32 i = 0; i < NumMaterials; ++i)
	{
		OriginalMaterials[i] = Mesh->GetMaterial(i);
		UMaterialInstanceDynamic* MID = Mesh->CreateDynamicMaterialInstance(i);
		DynamicMaterials[i] = MID;
	}

	bDynamicMaterialsInitialized = true;
}

USkeletalMeshComponent* UUWStatusEffectVisualComponent::GetOwnerMesh()
{
	if (CachedMesh)
	{
		return CachedMesh;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}

	// Try character's mesh first
	ACharacter* Character = Cast<ACharacter>(Owner);
	if (Character)
	{
		CachedMesh = Character->GetMesh();
		return CachedMesh;
	}

	// Fall back to any skeletal mesh component
	CachedMesh = Owner->FindComponentByClass<USkeletalMeshComponent>();
	return CachedMesh;
}

void UUWStatusEffectVisualComponent::BindToASC()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Owner);
	if (!ASI)
	{
		return;
	}

	UAbilitySystemComponent* ASC = ASI->GetAbilitySystemComponent();
	if (!ASC)
	{
		return;
	}

	CachedASC = ASC;

	// Bind to effect applied
	ASC->OnActiveGameplayEffectAddedDelegateToSelf.AddUObject(
		this, &UUWStatusEffectVisualComponent::OnGameplayEffectApplied);

	// Bind to effect removed — uses a lambda to adapt the delegate signature
	ASC->OnAnyGameplayEffectRemovedDelegate().AddUObject(
		this, &UUWStatusEffectVisualComponent::OnGameplayEffectRemoved);

	UE_LOG(LogUWStatusEffects, Verbose, TEXT("Bound to ASC on %s"), *Owner->GetName());
}

void UUWStatusEffectVisualComponent::UnbindFromASC()
{
	if (CachedASC)
	{
		CachedASC->OnActiveGameplayEffectAddedDelegateToSelf.RemoveAll(this);
		CachedASC->OnAnyGameplayEffectRemovedDelegate().RemoveAll(this);
		CachedASC = nullptr;
	}
}

void UUWStatusEffectVisualComponent::PopulateDefaultConfigs()
{
	EffectConfigs.Empty();

	// --- Burning ---
	{
		FUWStatusEffectVisualConfig Config;
		Config.EffectType = EUWStatusEffectVisual::Burning;
		Config.TriggerTag = UWTags::Status_Burning.GetTag();
		Config.BodyTint = FLinearColor(1.0f, 0.3f, 0.05f, 1.0f); // Red-orange
		Config.BodyTintIntensity = 0.6f;
		Config.EmissiveColor = FLinearColor(1.0f, 0.5f, 0.0f, 1.0f); // Orange emissive
		Config.EmissiveIntensity = 2.0f;
		Config.MaterialParameterName = FName("StatusTint");
		Config.AnimRateScale = 1.0f;
		Config.bPulsing = true;
		Config.PulseFrequency = 3.0f;
		EffectConfigs.Add(Config);
	}

	// --- Freezing ---
	{
		FUWStatusEffectVisualConfig Config;
		Config.EffectType = EUWStatusEffectVisual::Freezing;
		Config.TriggerTag = UWTags::Status_Frozen.GetTag();
		Config.BodyTint = FLinearColor(0.3f, 0.6f, 1.0f, 1.0f); // Ice blue
		Config.BodyTintIntensity = 0.7f;
		Config.EmissiveColor = FLinearColor(0.2f, 0.5f, 1.0f, 1.0f); // Blue emissive
		Config.EmissiveIntensity = 1.5f;
		Config.MaterialParameterName = FName("StatusTint");
		Config.DissolveAmount = 0.4f;
		Config.AnimRateScale = 0.3f;
		Config.bPulsing = false;
		EffectConfigs.Add(Config);
	}

	// --- Poisoned ---
	{
		FUWStatusEffectVisualConfig Config;
		Config.EffectType = EUWStatusEffectVisual::Poisoned;
		Config.TriggerTag = UWTags::Status_Poisoned.GetTag();
		Config.BodyTint = FLinearColor(0.1f, 0.8f, 0.1f, 1.0f); // Toxic green
		Config.BodyTintIntensity = 0.5f;
		Config.EmissiveColor = FLinearColor(0.0f, 1.0f, 0.2f, 1.0f);
		Config.EmissiveIntensity = 1.0f;
		Config.MaterialParameterName = FName("StatusTint");
		Config.AnimRateScale = 1.0f;
		Config.bPulsing = true;
		Config.PulseFrequency = 2.0f;
		EffectConfigs.Add(Config);
	}

	// --- Electrified ---
	{
		FUWStatusEffectVisualConfig Config;
		Config.EffectType = EUWStatusEffectVisual::Electrified;
		Config.TriggerTag = FGameplayTag::RequestGameplayTag(FName("UW.Status.Electrified"), false);
		Config.BodyTint = FLinearColor(1.0f, 1.0f, 0.2f, 1.0f); // Yellow
		Config.BodyTintIntensity = 0.5f;
		Config.EmissiveColor = FLinearColor(1.0f, 1.0f, 0.5f, 1.0f);
		Config.EmissiveIntensity = 3.0f;
		Config.MaterialParameterName = FName("StatusTint");
		Config.AnimRateScale = 1.0f;
		Config.bPulsing = true;
		Config.PulseFrequency = 8.0f; // Fast flicker
		EffectConfigs.Add(Config);
	}

	// --- Bleeding ---
	{
		FUWStatusEffectVisualConfig Config;
		Config.EffectType = EUWStatusEffectVisual::Bleeding;
		Config.TriggerTag = UWTags::Status_Bleeding.GetTag();
		Config.BodyTint = FLinearColor(0.5f, 0.0f, 0.0f, 1.0f); // Dark red
		Config.BodyTintIntensity = 0.4f;
		Config.EmissiveColor = FLinearColor(0.3f, 0.0f, 0.0f, 1.0f);
		Config.EmissiveIntensity = 0.5f;
		Config.MaterialParameterName = FName("StatusTint");
		Config.AnimRateScale = 1.0f;
		Config.bPulsing = true;
		Config.PulseFrequency = 1.2f; // Heartbeat rhythm
		EffectConfigs.Add(Config);
	}

	// --- Shielded ---
	{
		FUWStatusEffectVisualConfig Config;
		Config.EffectType = EUWStatusEffectVisual::Shielded;
		Config.TriggerTag = UWTags::Status_Shielded.GetTag();
		Config.BodyTint = FLinearColor(0.0f, 0.8f, 1.0f, 1.0f); // Cyan
		Config.BodyTintIntensity = 0.3f;
		Config.EmissiveColor = FLinearColor(0.0f, 0.6f, 1.0f, 1.0f);
		Config.EmissiveIntensity = 2.5f;
		Config.MaterialParameterName = FName("StatusTint");
		Config.AnimRateScale = 1.0f;
		Config.bPulsing = true;
		Config.PulseFrequency = 1.5f;
		EffectConfigs.Add(Config);
	}

	// --- Healing ---
	{
		FUWStatusEffectVisualConfig Config;
		Config.EffectType = EUWStatusEffectVisual::Healing;
		Config.TriggerTag = UWTags::Status_Regenerating.GetTag();
		Config.BodyTint = FLinearColor(0.2f, 1.0f, 0.4f, 1.0f); // Bright green
		Config.BodyTintIntensity = 0.3f;
		Config.EmissiveColor = FLinearColor(0.1f, 1.0f, 0.3f, 1.0f);
		Config.EmissiveIntensity = 1.5f;
		Config.MaterialParameterName = FName("StatusTint");
		Config.AnimRateScale = 1.0f;
		Config.bPulsing = true;
		Config.PulseFrequency = 2.0f;
		EffectConfigs.Add(Config);
	}

	// --- Stunned ---
	{
		FUWStatusEffectVisualConfig Config;
		Config.EffectType = EUWStatusEffectVisual::Stunned;
		Config.TriggerTag = UWTags::Status_Stunned.GetTag();
		Config.BodyTint = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f); // White flash
		Config.BodyTintIntensity = 0.2f;
		Config.EmissiveColor = FLinearColor(1.0f, 1.0f, 0.5f, 1.0f);
		Config.EmissiveIntensity = 0.5f;
		Config.MaterialParameterName = FName("StatusTint");
		Config.AnimRateScale = 0.0f; // Frozen in place
		Config.bPulsing = true;
		Config.PulseFrequency = 4.0f;
		EffectConfigs.Add(Config);
	}

	// --- Slowed ---
	{
		FUWStatusEffectVisualConfig Config;
		Config.EffectType = EUWStatusEffectVisual::Slowed;
		Config.TriggerTag = UWTags::Status_Slowed.GetTag();
		Config.BodyTint = FLinearColor(0.4f, 0.6f, 0.9f, 1.0f); // Subtle blue
		Config.BodyTintIntensity = 0.25f;
		Config.EmissiveColor = FLinearColor(0.3f, 0.5f, 0.8f, 1.0f);
		Config.EmissiveIntensity = 0.5f;
		Config.MaterialParameterName = FName("StatusTint");
		Config.AnimRateScale = 0.5f;
		Config.bPulsing = false;
		EffectConfigs.Add(Config);
	}

	// --- Hasted ---
	{
		FUWStatusEffectVisualConfig Config;
		Config.EffectType = EUWStatusEffectVisual::Hasted;
		Config.TriggerTag = UWTags::Status_Hasted.GetTag();
		Config.BodyTint = FLinearColor(1.0f, 0.9f, 0.2f, 1.0f); // Golden yellow
		Config.BodyTintIntensity = 0.3f;
		Config.EmissiveColor = FLinearColor(1.0f, 0.8f, 0.1f, 1.0f);
		Config.EmissiveIntensity = 2.0f;
		Config.MaterialParameterName = FName("StatusTint");
		Config.AnimRateScale = 1.5f;
		Config.bPulsing = false;
		EffectConfigs.Add(Config);
	}

	// --- Invisible ---
	{
		FUWStatusEffectVisualConfig Config;
		Config.EffectType = EUWStatusEffectVisual::Invisible;
		Config.TriggerTag = UWTags::Status_Invisible.GetTag();
		Config.BodyTint = FLinearColor(0.5f, 0.5f, 0.5f, 1.0f); // Neutral
		Config.BodyTintIntensity = 0.1f;
		Config.EmissiveColor = FLinearColor(0.8f, 0.8f, 1.0f, 1.0f); // Faint shimmer
		Config.EmissiveIntensity = 0.3f;
		Config.MaterialParameterName = FName("StatusTint");
		Config.DissolveAmount = 0.8f; // High dissolve for transparency
		Config.AnimRateScale = 1.0f;
		Config.bPulsing = true;
		Config.PulseFrequency = 1.0f; // Slow shimmer
		EffectConfigs.Add(Config);
	}
}

void UUWStatusEffectVisualComponent::RecomputeBlendedVisuals()
{
	if (ActiveEffectDurations.Num() == 0)
	{
		// No active effects — clean up everything
		RemoveBodyTint();
		RestoreAnimRate();
		RemovePostProcess();
		return;
	}

	// Blend body tints additively across all active effects
	FLinearColor BlendedTint = FLinearColor::Black;
	float BlendedIntensity = 0.0f;
	FLinearColor BlendedEmissive = FLinearColor::Black;
	float BlendedEmissiveIntensity = 0.0f;
	float BlendedDissolve = 0.0f;
	FName ParamName = FName("StatusTint");
	bool bAnyPostProcess = false;

	for (const auto& Pair : ActiveEffectDurations)
	{
		const FUWStatusEffectVisualConfig* Config = FindConfig(Pair.Key);
		if (!Config)
		{
			continue;
		}

		// Additive tint blending
		BlendedTint += Config->BodyTint * Config->BodyTintIntensity;
		BlendedIntensity += Config->BodyTintIntensity;

		// Additive emissive blending
		BlendedEmissive += Config->EmissiveColor * Config->EmissiveIntensity;
		BlendedEmissiveIntensity += Config->EmissiveIntensity;

		// Max dissolve
		BlendedDissolve = FMath::Max(BlendedDissolve, Config->DissolveAmount);

		// Use first non-default param name
		if (Config->MaterialParameterName != NAME_None)
		{
			ParamName = Config->MaterialParameterName;
		}

		// Track post-process
		if (Config->bAffectsPostProcess)
		{
			bAnyPostProcess = true;
		}
	}

	// Normalize blended tint to prevent over-saturation
	if (BlendedIntensity > 1.0f)
	{
		BlendedTint /= BlendedIntensity;
		BlendedIntensity = FMath::Min(BlendedIntensity, 1.0f);
	}

	// Apply blended material parameters
	if (BlendedIntensity > 0.0f || BlendedEmissiveIntensity > 0.0f || BlendedDissolve > 0.0f)
	{
		ApplyBodyTint(BlendedTint, BlendedIntensity, BlendedEmissive, BlendedEmissiveIntensity, ParamName, BlendedDissolve);
	}
	else
	{
		RemoveBodyTint();
	}

	// Apply blended animation rate (use the most extreme modifier)
	const float BlendedAnimRate = ComputeBlendedAnimRate();
	if (FMath::Abs(BlendedAnimRate - 1.0f) > KINDA_SMALL_NUMBER)
	{
		ApplyAnimRateScale(BlendedAnimRate);
	}
	else
	{
		RestoreAnimRate();
	}

	// Post-process: apply the first active effect that has post-process enabled
	if (bAnyPostProcess)
	{
		for (const auto& Pair : ActiveEffectDurations)
		{
			const FUWStatusEffectVisualConfig* Config = FindConfig(Pair.Key);
			if (Config && Config->bAffectsPostProcess)
			{
				ApplyPostProcess(Config->PostProcessEffect);
				break; // Only one post-process at a time
			}
		}
	}
	else
	{
		RemovePostProcess();
	}
}

void UUWStatusEffectVisualComponent::ApplyVisualsForEffect(EUWStatusEffectVisual Effect, const FUWStatusEffectVisualConfig& Config)
{
	// Particles are per-effect (not blended)
	ApplyParticleEffect(Effect, Config);

	// Sound loops are per-effect
	PlaySoundLoop(Effect, Config);

	// Body tint, anim rate, and post-process are blended in RecomputeBlendedVisuals
}

void UUWStatusEffectVisualComponent::RemoveVisualsForEffect(EUWStatusEffectVisual Effect)
{
	RemoveParticleEffect(Effect);
	RemoveSoundLoop(Effect);

	// Body tint, anim rate, and post-process are recalculated via RecomputeBlendedVisuals
}

float UUWStatusEffectVisualComponent::ComputeBlendedAnimRate() const
{
	// Use the most extreme anim rate deviation from 1.0
	// If both slow and fast effects are active, slow takes priority (defensive)
	float MostExtreme = 1.0f;
	bool bHasSlowEffect = false;

	for (const auto& Pair : ActiveEffectDurations)
	{
		const FUWStatusEffectVisualConfig* Config = FindConfig(Pair.Key);
		if (!Config)
		{
			continue;
		}

		if (Config->AnimRateScale < 1.0f)
		{
			bHasSlowEffect = true;
			MostExtreme = FMath::Min(MostExtreme, Config->AnimRateScale);
		}
		else if (Config->AnimRateScale > 1.0f && !bHasSlowEffect)
		{
			MostExtreme = FMath::Max(MostExtreme, Config->AnimRateScale);
		}
	}

	return MostExtreme;
}

bool UUWStatusEffectVisualComponent::HasAnyPostProcessEffect() const
{
	for (const auto& Pair : ActiveEffectDurations)
	{
		const FUWStatusEffectVisualConfig* Config = FindConfig(Pair.Key);
		if (Config && Config->bAffectsPostProcess)
		{
			return true;
		}
	}
	return false;
}
