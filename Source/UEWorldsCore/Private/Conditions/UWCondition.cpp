// Copyright NALWorlds Team. All Rights Reserved.

#include "Conditions/UWCondition.h"
#include "Conditions/UWConditionTypes.h"
#include "GameplayTagAssetInterface.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/PrimitiveComponent.h"

// ============================================================================
// Composition: And / Or / Not
// ============================================================================

bool UUWCondition_And::Evaluate_Implementation(AActor* Context) const
{
	for (const UUWCondition* Cond : Conditions)
	{
		if (Cond && !Cond->Evaluate(Context))
		{
			return false;
		}
	}
	return Conditions.Num() > 0;
}

FString UUWCondition_And::GetDescription() const
{
	return FString::Printf(TEXT("AND (%d conditions)"), Conditions.Num());
}

bool UUWCondition_Or::Evaluate_Implementation(AActor* Context) const
{
	for (const UUWCondition* Cond : Conditions)
	{
		if (Cond && Cond->Evaluate(Context))
		{
			return true;
		}
	}
	return false;
}

FString UUWCondition_Or::GetDescription() const
{
	return FString::Printf(TEXT("OR (%d conditions)"), Conditions.Num());
}

bool UUWCondition_Not::Evaluate_Implementation(AActor* Context) const
{
	return Condition ? !Condition->Evaluate(Context) : true;
}

FString UUWCondition_Not::GetDescription() const
{
	return FString::Printf(TEXT("NOT (%s)"), Condition ? *Condition->GetDescription() : TEXT("null"));
}

// ============================================================================
// Tag Match
// ============================================================================

bool UUWCondition_TagMatch::Evaluate_Implementation(AActor* Context) const
{
	if (!Context || RequiredTags.IsEmpty())
	{
		return false;
	}

	FGameplayTagContainer ActorTags;
	if (IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Context))
	{
		TagInterface->GetOwnedGameplayTags(ActorTags);
	}

	switch (MatchType)
	{
	case EUWTagMatchType::HasAll:
		return ActorTags.HasAll(RequiredTags);
	case EUWTagMatchType::HasAny:
		return ActorTags.HasAny(RequiredTags);
	case EUWTagMatchType::HasNone:
		return !ActorTags.HasAny(RequiredTags);
	}
	return false;
}

FString UUWCondition_TagMatch::GetDescription() const
{
	return FString::Printf(TEXT("Tags %s %s"),
		MatchType == EUWTagMatchType::HasAll ? TEXT("has all") :
		MatchType == EUWTagMatchType::HasAny ? TEXT("has any") : TEXT("has none"),
		*RequiredTags.ToStringSimple());
}

// ============================================================================
// Property Compare (generic float/int via UE Reflection)
// ============================================================================

bool UUWCondition_PropertyCompare::TryReadFloat(AActor* Actor, float& OutValue) const
{
	if (!Actor || PropertyName.IsNone())
	{
		return false;
	}

	FProperty* Prop = Actor->GetClass()->FindPropertyByName(PropertyName);
	if (!Prop)
	{
		return false;
	}

	const void* ValuePtr = Prop->ContainerPtrToValuePtr<void>(Actor);

	if (const FFloatProperty* FloatProp = CastField<FFloatProperty>(Prop))
	{
		OutValue = FloatProp->GetPropertyValue(ValuePtr);
		return true;
	}
	if (const FDoubleProperty* DoubleProp = CastField<FDoubleProperty>(Prop))
	{
		OutValue = static_cast<float>(DoubleProp->GetPropertyValue(ValuePtr));
		return true;
	}
	if (const FIntProperty* IntProp = CastField<FIntProperty>(Prop))
	{
		OutValue = static_cast<float>(IntProp->GetPropertyValue(ValuePtr));
		return true;
	}

	return false;
}

bool UUWCondition_PropertyCompare::Evaluate_Implementation(AActor* Context) const
{
	float Value = 0.0f;
	if (!TryReadFloat(Context, Value))
	{
		return false;
	}

	switch (Operator)
	{
	case EUWCompareOp::Equal:				return FMath::IsNearlyEqual(Value, Threshold);
	case EUWCompareOp::NotEqual:			return !FMath::IsNearlyEqual(Value, Threshold);
	case EUWCompareOp::GreaterThan:			return Value > Threshold;
	case EUWCompareOp::GreaterThanOrEqual:	return Value >= Threshold;
	case EUWCompareOp::LessThan:			return Value < Threshold;
	case EUWCompareOp::LessThanOrEqual:		return Value <= Threshold;
	}
	return false;
}

FString UUWCondition_PropertyCompare::GetDescription() const
{
	static const TCHAR* OpStrings[] = {
		TEXT("=="), TEXT("!="), TEXT(">"), TEXT(">="), TEXT("<"), TEXT("<=")
	};
	return FString::Printf(TEXT("%s %s %.1f"),
		*PropertyName.ToString(),
		OpStrings[static_cast<int32>(Operator)],
		Threshold);
}

// ============================================================================
// Zone Occupied
// ============================================================================

bool UUWCondition_ZoneOccupied::Evaluate_Implementation(AActor* Context) const
{
	if (!Context || ZoneActorID.IsNone())
	{
		return false;
	}

	UWorld* World = Context->GetWorld();
	if (!World)
	{
		return false;
	}

	// Find the zone actor by ID tag or name
	const FString ZoneIDStr = ZoneActorID.ToString();
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor->GetName() == ZoneIDStr || Actor->GetActorNameOrLabel() == ZoneIDStr)
		{
			// Count overlapping actors on the first primitive component
			if (UPrimitiveComponent* PrimComp = Actor->FindComponentByClass<UPrimitiveComponent>())
			{
				TArray<AActor*> Overlapping;
				Actor->GetOverlappingActors(Overlapping);
				return Overlapping.Num() >= MinOccupants;
			}
		}
	}

	return false;
}

FString UUWCondition_ZoneOccupied::GetDescription() const
{
	return FString::Printf(TEXT("Zone '%s' has >= %d occupants"), *ZoneActorID.ToString(), MinOccupants);
}
