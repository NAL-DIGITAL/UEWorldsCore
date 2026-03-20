// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Dialogue/UWInkAdapter.h"

#if WITH_DEV_AUTOMATION_TESTS

// Note: Full integration tests require PIE + Inkpot subsystem + story assets.
// These tests verify the adapter class construction and binding API surface.

// ============================================================================
// Test: Adapter creation and null safety
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkAdapterNullSafety,
	"UEWorlds.Social.InkAdapter.NullSafety",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FInkAdapterNullSafety::RunTest(const FString& Parameters)
{
	auto* Adapter = NewObject<UUWInkAdapter>();
	TestNotNull(TEXT("Adapter created"), Adapter);

	// Binding with null story should not crash
	Adapter->BindToStory(nullptr, nullptr);
	TestNull(TEXT("No story bound after null bind"), Adapter->GetBoundStory());

	// Unbind on unbound adapter should not crash
	Adapter->UnbindFromStory();
	TestNull(TEXT("Still no story after unbind"), Adapter->GetBoundStory());

	return true;
}

// ============================================================================
// Test: Adapter class has expected external function set
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkAdapterClassExists,
	"UEWorlds.Social.InkAdapter.ClassExists",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FInkAdapterClassExists::RunTest(const FString& Parameters)
{
	// Verify UUWInkAdapter is a valid UClass
	UClass* AdapterClass = UUWInkAdapter::StaticClass();
	TestNotNull(TEXT("UUWInkAdapter class exists"), AdapterClass);
	TestTrue(TEXT("Is child of UObject"), AdapterClass->IsChildOf(UObject::StaticClass()));

	// Verify the binding functions exist as UFUNCTIONs
	TestNotNull(TEXT("BindToStory function"), AdapterClass->FindFunctionByName(TEXT("BindToStory")));
	TestNotNull(TEXT("UnbindFromStory function"), AdapterClass->FindFunctionByName(TEXT("UnbindFromStory")));
	TestNotNull(TEXT("GetBoundStory function"), AdapterClass->FindFunctionByName(TEXT("GetBoundStory")));

	return true;
}

// ============================================================================
// Test: Multiple bind/unbind cycles are safe
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkAdapterMultipleCycles,
	"UEWorlds.Social.InkAdapter.MultipleCycles",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FInkAdapterMultipleCycles::RunTest(const FString& Parameters)
{
	auto* Adapter = NewObject<UUWInkAdapter>();

	// Multiple unbind calls should be safe
	Adapter->UnbindFromStory();
	Adapter->UnbindFromStory();
	Adapter->UnbindFromStory();

	TestNull(TEXT("No story after multiple unbinds"), Adapter->GetBoundStory());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
