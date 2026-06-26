// Copyright NALWorlds Team. All Rights Reserved.
//
// Ported from ByTalent/TalentCore/Templates/TAsyncGatherer.h
// Original concept: collect N async results into one completion callback.
//
// Usage:
//   TArray<TFunction<void(TFunction<void(int32&&)>)>> Funcs;
//   Funcs.Add([](auto Done){ AsyncTask([Done]{ Done(42); }); });
//   Funcs.Add([](auto Done){ AsyncTask([Done]{ Done(7); }); });
//   AsyncGather<int32>(MoveTemp(Funcs), [](const TArray<int32>& Results){ /* both done */ });

#pragma once

#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"

template<typename TResultType>
class TUWAsyncGatherer : public TSharedFromThis<TUWAsyncGatherer<TResultType>>
{
public:
	using FResultArray = TArray<TResultType>;
	using FCompletionCallback = TFunction<void(const FResultArray&)>;

	TUWAsyncGatherer(const int32 InExpectedCount, FCompletionCallback InCallback)
		: ExpectedCount(InExpectedCount)
		, CompletionCallback(MoveTemp(InCallback))
	{
		Results.Reserve(InExpectedCount);
	}

	void AddResult(TResultType&& InResult)
	{
		Results.Add(MoveTemp(InResult));
		if (Results.Num() == ExpectedCount)
		{
			CompletionCallback(Results);
		}
	}

	void AddResult(const TResultType& InResult)
	{
		Results.Add(InResult);
		if (Results.Num() == ExpectedCount)
		{
			CompletionCallback(Results);
		}
	}

private:
	int32 ExpectedCount = 0;
	FResultArray Results;
	FCompletionCallback CompletionCallback;
};

template<typename TResultType>
void UWAsyncGather(
	TArray<TFunction<void(TFunction<void(TResultType&&)>)>>&& AsyncFunctions,
	TFunction<void(const TArray<TResultType>&)> OnAllCompleted)
{
	const int32 NumFunctions = AsyncFunctions.Num();
	auto Gatherer = MakeShared<TUWAsyncGatherer<TResultType>>(NumFunctions, MoveTemp(OnAllCompleted));

	for (const auto& AsyncFunction : AsyncFunctions)
	{
		AsyncFunction([Gatherer](TResultType&& Result)
		{
			Gatherer->AddResult(MoveTemp(Result));
		});
	}
}
