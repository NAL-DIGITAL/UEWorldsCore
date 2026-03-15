// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWEffectVolume.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "GameplayTagAssetInterface.h"
#include "UEWorldsGameplay.h"

AUWEffectVolume::AUWEffectVolume()
{
	bShowBoundary = false;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::Static;
}

void AUWEffectVolume::BeginPlay()
{
	Super::BeginPlay();

	OnActorEntered.AddDynamic(this, &AUWEffectVolume::HandleActorEntered);
	OnActorExited.AddDynamic(this, &AUWEffectVolume::HandleActorExited);
}

void AUWEffectVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveAllEffects();
	Super::EndPlay(EndPlayReason);
}

void AUWEffectVolume::HandleActorEntered(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return;
	}

	if (!PassesTagFilter(Actor))
	{
		return;
	}

	ApplyEffectsToActor(Actor);
}

void AUWEffectVolume::HandleActorExited(AUWZone* Zone, AActor* Actor)
{
	if (!Actor || !HasAuthority())
	{
		return;
	}

	RemoveEffectsFromActor(Actor);
}

bool AUWEffectVolume::PassesTagFilter(AActor* Actor) const
{
	if (RequiredActorTags.IsEmpty())
	{
		return true;
	}

	if (const IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Actor))
	{
		FGameplayTagContainer ActorTags;
		TagInterface->GetOwnedGameplayTags(ActorTags);
		return ActorTags.HasAll(RequiredActorTags);
	}

	return false;
}

UAbilitySystemComponent* AUWEffectVolume::GetASCFromActor(AActor* Actor) const
{
	if (!Actor)
	{
		return nullptr;
	}

	if (const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Actor))
	{
		return ASI->GetAbilitySystemComponent();
	}

	return nullptr;
}

void AUWEffectVolume::ApplyEffectsToActor(AActor* Actor)
{
	UAbilitySystemComponent* ASC = GetASCFromActor(Actor);
	if (!ASC)
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("EffectVolume %s: Actor %s has no AbilitySystemComponent"),
			*GetName(), *Actor->GetName());
		return;
	}

	TArray<FActiveGameplayEffectHandle>& Handles = ActiveEffectHandles.FindOrAdd(Actor);

	for (const TSubclassOf<UGameplayEffect>& EffectClass : EffectsToApply)
	{
		if (!EffectClass)
		{
			continue;
		}

		FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
		ContextHandle.AddSourceObject(this);

		FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(EffectClass, 1.0f, ContextHandle);
		if (SpecHandle.IsValid())
		{
			// Add granted tags to the spec
			if (!GrantedTags.IsEmpty())
			{
				SpecHandle.Data->AppendDynamicAssetTags(GrantedTags);
			}

			FActiveGameplayEffectHandle Handle = ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
			if (Handle.IsValid())
			{
				Handles.Add(Handle);
			}
		}
	}

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("EffectVolume %s: Applied %d effects to %s"),
		*GetName(), Handles.Num(), *Actor->GetName());

	K2_OnEffectsApplied(Actor);
}

void AUWEffectVolume::RemoveEffectsFromActor(AActor* Actor)
{
	TArray<FActiveGameplayEffectHandle> Handles;
	if (!ActiveEffectHandles.RemoveAndCopyValue(Actor, Handles))
	{
		return;
	}

	UAbilitySystemComponent* ASC = GetASCFromActor(Actor);
	if (!ASC)
	{
		return;
	}

	for (const FActiveGameplayEffectHandle& Handle : Handles)
	{
		if (Handle.IsValid())
		{
			ASC->RemoveActiveGameplayEffect(Handle);
		}
	}

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("EffectVolume %s: Removed %d effects from %s"),
		*GetName(), Handles.Num(), *Actor->GetName());

	K2_OnEffectsRemoved(Actor);
}

void AUWEffectVolume::RemoveAllEffects()
{
	TArray<TWeakObjectPtr<AActor>> ActorsToClean;
	ActiveEffectHandles.GetKeys(ActorsToClean);

	for (const TWeakObjectPtr<AActor>& WeakActor : ActorsToClean)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			RemoveEffectsFromActor(Actor);
		}
	}

	ActiveEffectHandles.Empty();
}
