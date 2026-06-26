// Copyright NALWorlds Team. All Rights Reserved.
//
// Ported from constructorapp/Core/Optimization/GenericCache.h and
// ByTalent/TalentCore/Templates/TGenericCache.h.
//
// Two cache types:
//   TUWCache<Key, Value>      — unbounded keyed map cache
//   TUWFifoCache<Key, Value>  — bounded LRU cache (evicts least recent on overflow)

#pragma once

#include "CoreMinimal.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWCache, Log, All);

template<typename Key, typename Value>
class TUWCache
{
public:
	TUWCache() = default;
	explicit TUWCache(const FString& InCacheName) : InterfaceName(InCacheName) {}
	TUWCache(const TUWCache&) = default;
	TUWCache(TUWCache&&) = default;
	virtual ~TUWCache() = default;

	void Add(const Key& InKey, const Value& InValue)
	{
		CacheProtected.Add(InKey, InValue);
		ensureAlwaysMsgf(CacheProtected.Contains(InKey),
			TEXT("UWCache[%s]: insert failed for key"), *InterfaceName);
	}

	bool Remove(const Key& InKey)
	{
		if (!IsInCache(InKey))
		{
			return false;
		}
		CacheProtected.Remove(InKey);
		return !IsInCache(InKey);
	}

	bool RemoveAndCopy(const Key& InKey, Value& OutCopy)
	{
		if (!IsInCache(InKey))
		{
			return false;
		}
		return CacheProtected.RemoveAndCopyValue(InKey, OutCopy);
	}

	bool Get(const Key& InKey, Value& OutValue)
	{
		if (Value* Found = CacheProtected.Find(InKey))
		{
			OutValue = *Found;
			return true;
		}
		return false;
	}

	virtual bool IsInCache(const Key& InKey)
	{
		return CacheProtected.Contains(InKey);
	}

	virtual void Empty()
	{
		CacheProtected.Empty();
	}

	int32 Num() const noexcept { return CacheProtected.Num(); }

	const TMap<Key, Value>& GetData() const noexcept { return CacheProtected; }

	FString Display() const
	{
		const FString Out = FString::Printf(TEXT("UWCache[%s] size=%d"),
			*InterfaceName, CacheProtected.Num());
		UE_LOG(LogUWCache, Verbose, TEXT("%s"), *Out);
		return Out;
	}

protected:
	TMap<Key, Value> CacheProtected;
	FString InterfaceName;
};

// Bounded FIFO/LRU cache. When CacheProtected.Num() exceeds MaxSize, oldest key
// (front of LruProtected) is evicted. Adding an existing key refreshes its position.
template<typename Key, typename Value>
class TUWFifoCache : public TUWCache<Key, TTuple<Value, Key>>
{
	using FBase = TUWCache<Key, TTuple<Value, Key>>;
	using FBase::CacheProtected;
	using FBase::InterfaceName;
public:
	using TValue = TTuple<Value, Key>;

	TUWFifoCache() = default;
	explicit TUWFifoCache(const int32 InCacheSize) : MaxSizeProtected(InCacheSize) {}
	TUWFifoCache(const FString& InCacheName, const int32 InCacheSize)
	{
		InterfaceName = InCacheName;
		MaxSizeProtected = InCacheSize;
	}
	TUWFifoCache(const TUWFifoCache&) = default;
	TUWFifoCache(TUWFifoCache&&) = default;
	virtual ~TUWFifoCache() = default;

	void Add(const Key& InKey, const Value& InValue)
	{
		if (IsInCache(InKey))
		{
			RemoveFromList(InKey);
			CacheProtected.Remove(InKey);
		}

		LruProtected.Add(InKey);
		CacheProtected.Add(InKey, MakeTuple(InValue, LruProtected.Last()));

		if (MaxSizeProtected > 0 && CacheProtected.Num() > MaxSizeProtected)
		{
			CacheProtected.Remove(LruProtected[0]);
			LruProtected.RemoveAt(0);
		}
	}

	bool Get(const Key& InKey, Value& OutValue)
	{
		if (TValue* Found = CacheProtected.Find(InKey))
		{
			OutValue = Found->Key;
			return true;
		}
		return false;
	}

	bool Remove(const Key& InKey)
	{
		if (!IsInCache(InKey))
		{
			return false;
		}
		RemoveFromList(InKey);
		return CacheProtected.Remove(InKey) > 0;
	}

	bool RemoveAndCopy(const Key& InKey, Value& OutValue)
	{
		if (!IsInCache(InKey))
		{
			return false;
		}
		RemoveFromList(InKey);
		TValue TempValue;
		const bool bOk = CacheProtected.RemoveAndCopyValue(InKey, TempValue);
		if (bOk)
		{
			OutValue = TempValue.Key;
		}
		return bOk;
	}

	virtual bool IsInCache(const Key& InKey) override
	{
		return LruProtected.Contains(InKey);
	}

	virtual void Empty() override
	{
		CacheProtected.Empty();
		LruProtected.Empty();
	}

	int32 GetMaxSize() const noexcept { return MaxSizeProtected; }

private:
	void RemoveFromList(const Key& InKey)
	{
		LruProtected.Remove(InKey);
	}

protected:
	TArray<Key> LruProtected;
	int32 MaxSizeProtected = 0;
};
