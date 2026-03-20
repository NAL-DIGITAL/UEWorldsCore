// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWSmartLocationTypes.h"

// =============================================================================
// FUWTuple
// =============================================================================

bool FUWTuple::operator==(const FUWTuple& Other) const
{
	if (Predicate != Other.Predicate)
	{
		return false;
	}
	if (Args.Num() != Other.Args.Num())
	{
		return false;
	}
	for (int32 i = 0; i < Args.Num(); ++i)
	{
		if (Args[i] != Other.Args[i])
		{
			return false;
		}
	}
	return true;
}

FUWTuple FUWTuple::Make(FName InPredicate, TArray<FName> InArgs)
{
	FUWTuple Result;
	Result.Predicate = InPredicate;
	Result.Args = MoveTemp(InArgs);
	Result.Timestamp = 0.0;
	return Result;
}

// =============================================================================
// FUWTupleSpace — helper: does a tuple match a predicate + arg pattern?
// =============================================================================

namespace UWTupleSpaceInternal
{
	/** Check if a single tuple matches a predicate name and arg pattern.
	 *  NAME_None in the pattern = wildcard (matches anything at that position).
	 *  If ArgPattern is empty, matches all tuples with the given Predicate. */
	static bool MatchesTuple(const FUWTuple& Tuple, FName Predicate, const TArray<FName>& ArgPattern)
	{
		if (Tuple.Predicate != Predicate)
		{
			return false;
		}

		// Empty pattern matches any args
		if (ArgPattern.Num() == 0)
		{
			return true;
		}

		// Arg count must match
		if (Tuple.Args.Num() != ArgPattern.Num())
		{
			return false;
		}

		for (int32 i = 0; i < ArgPattern.Num(); ++i)
		{
			// NAME_None = wildcard
			if (ArgPattern[i] != NAME_None && ArgPattern[i] != Tuple.Args[i])
			{
				return false;
			}
		}

		return true;
	}
}

// =============================================================================
// FUWTupleSpace
// =============================================================================

void FUWTupleSpace::Add(const FUWTuple& Tuple)
{
	Store.Add(Tuple.Predicate, Tuple);
}

bool FUWTupleSpace::Remove(const FUWTuple& Tuple)
{
	// Find all tuples with this predicate, remove the first exact match
	TArray<FUWTuple> Values;
	Store.MultiFind(Tuple.Predicate, Values);

	for (const FUWTuple& Existing : Values)
	{
		if (Existing == Tuple)
		{
			// Remove one matching entry
			Store.RemoveSingle(Tuple.Predicate, Existing);
			return true;
		}
	}

	return false;
}

int32 FUWTupleSpace::RemoveMatching(FName Predicate, const TArray<FName>& ArgPattern)
{
	TArray<FUWTuple> Values;
	Store.MultiFind(Predicate, Values);

	int32 Removed = 0;
	for (const FUWTuple& Existing : Values)
	{
		if (UWTupleSpaceInternal::MatchesTuple(Existing, Predicate, ArgPattern))
		{
			Store.RemoveSingle(Predicate, Existing);
			++Removed;
		}
	}

	return Removed;
}

TArray<FUWTuple> FUWTupleSpace::Query(FName Predicate, const TArray<FName>& ArgPattern) const
{
	TArray<FUWTuple> Result;
	TArray<FUWTuple> Values;
	Store.MultiFind(Predicate, Values);

	for (const FUWTuple& Existing : Values)
	{
		if (UWTupleSpaceInternal::MatchesTuple(Existing, Predicate, ArgPattern))
		{
			Result.Add(Existing);
		}
	}

	return Result;
}

bool FUWTupleSpace::Contains(FName Predicate, const TArray<FName>& ArgPattern) const
{
	TArray<FUWTuple> Values;
	Store.MultiFind(Predicate, Values);

	for (const FUWTuple& Existing : Values)
	{
		if (UWTupleSpaceInternal::MatchesTuple(Existing, Predicate, ArgPattern))
		{
			return true;
		}
	}

	return false;
}

bool FUWTupleSpace::EvaluatePredicate(const FUWTuplePredicate& Pred) const
{
	const bool bFound = Contains(Pred.Predicate, Pred.ArgPattern);
	// If negated, we want it NOT to be found
	return Pred.bNegated ? !bFound : bFound;
}

bool FUWTupleSpace::EvaluateAll(const TArray<FUWTuplePredicate>& Predicates) const
{
	for (const FUWTuplePredicate& Pred : Predicates)
	{
		if (!EvaluatePredicate(Pred))
		{
			return false;
		}
	}
	return true;
}

void FUWTupleSpace::Clear()
{
	Store.Empty();
}

int32 FUWTupleSpace::Num() const
{
	return Store.Num();
}
