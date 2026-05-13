// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Misc/Guid.h"

class IHttpRequest;
class IHttpResponse;

/**
 * Shared utilities for UWWorldsServiceClient and UWPaymentClient HTTP layer.
 *
 * Provides:
 *   - Idempotency key generation (uuid-v4 lowercase, hyphenated).
 *   - HTTP status classification helpers (5xx, 4xx, network failure).
 *   - Exponential backoff delay computation for retry policies.
 *
 * Header-only: no module dependencies beyond Core + HTTP.
 */
namespace UW::Http
{
	/**
	 * Generate a fresh idempotency key (lowercase UUID with hyphens, e.g.
	 * "550e8400-e29b-41d4-a716-446655440000"). Backend accepts up to 100 chars.
	 */
	FORCEINLINE FString GenerateIdempotencyKey()
	{
		return FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphensLower);
	}

	/** True for HTTP 5xx server-error responses. */
	FORCEINLINE bool IsRetryableServerError(int32 StatusCode)
	{
		return StatusCode >= 500 && StatusCode < 600;
	}

	/** True for HTTP 4xx client-error responses (never retry these). */
	FORCEINLINE bool IsClientError(int32 StatusCode)
	{
		return StatusCode >= 400 && StatusCode < 500;
	}

	/**
	 * Backoff schedule: attempt index (0-based) -> milliseconds.
	 * 200ms, 600ms, 1800ms — capped at 1800 ms beyond attempt 2.
	 */
	FORCEINLINE int32 GetBackoffMs(int32 AttemptIndex)
	{
		switch (AttemptIndex)
		{
		case 0:  return 200;
		case 1:  return 600;
		default: return 1800;
		}
	}
}
