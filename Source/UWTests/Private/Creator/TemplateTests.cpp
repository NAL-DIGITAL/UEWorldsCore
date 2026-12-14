// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Creator/UWWorldFormat.h"
#include "Creator/UWTemplateResolver.h"

#if WITH_DEV_AUTOMATION_TESTS

// ============================================================================
// Helper: build a minimal template record
// ============================================================================

static FUWActorRecord MakeTemplate(const FString& ID, const FString& ClassPath,
	const TMap<FString, FUWPropertyValue>& Props = {})
{
	FUWActorRecord Rec;
	Rec.ActorID = ID;
	Rec.bIsTemplate = true;
	Rec.ClassPath = ClassPath;
	Rec.Properties = Props;
	return Rec;
}

static FUWActorRecord MakeInstance(const FString& ID, const FString& TemplateID,
	const FVector& Location = FVector::ZeroVector)
{
	FUWActorRecord Rec;
	Rec.ActorID = ID;
	Rec.TemplateID = TemplateID;
	Rec.Location = Location;
	return Rec;
}

// ============================================================================
// Test: Basic template inheritance
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTemplateBasicInheritance,
	"UEWorlds.Creator.Template.BasicInheritance",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTemplateBasicInheritance::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;

	// Template: a switch with SwitchType=Toggle, Cooldown=0.5
	TMap<FString, FUWPropertyValue> TemplateProps;
	TemplateProps.Add(TEXT("SwitchType"), FUWPropertyValue::FromString(TEXT("Toggle")));
	TemplateProps.Add(TEXT("Cooldown"), FUWPropertyValue::FromFloat(0.5f));
	Doc.Actors.Add(MakeTemplate(TEXT("Tmpl_Switch"), TEXT("/Script/UWObjects.UWSwitch"), TemplateProps));

	// Instance: inherits from template, placed at (100,200,0)
	Doc.Actors.Add(MakeInstance(TEXT("Switch_1"), TEXT("Tmpl_Switch"), FVector(100, 200, 0)));

	FUWTemplateResolver::ResolveAll(Doc);

	// Find the resolved instance
	const FUWActorRecord* Resolved = Doc.FindActor(TEXT("Switch_1"));
	TestNotNull(TEXT("Instance found after resolve"), Resolved);
	if (!Resolved) return false;

	TestEqual(TEXT("ClassPath inherited"), Resolved->ClassPath, FString(TEXT("/Script/UWObjects.UWSwitch")));
	TestTrue(TEXT("Location preserved"), Resolved->Location.Equals(FVector(100, 200, 0), 0.01f));
	TestTrue(TEXT("SwitchType inherited"), Resolved->Properties.Contains(TEXT("SwitchType")));
	TestEqual(TEXT("SwitchType value"), Resolved->Properties[TEXT("SwitchType")].GetString(), TEXT("Toggle"));
	TestTrue(TEXT("Cooldown inherited"), Resolved->Properties.Contains(TEXT("Cooldown")));
	TestTrue(TEXT("TemplateID cleared"), Resolved->TemplateID.IsEmpty());
	TestFalse(TEXT("Not a template"), Resolved->bIsTemplate);

	return true;
}

// ============================================================================
// Test: Instance overrides template property
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTemplatePropertyOverride,
	"UEWorlds.Creator.Template.PropertyOverride",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTemplatePropertyOverride::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;

	TMap<FString, FUWPropertyValue> TemplateProps;
	TemplateProps.Add(TEXT("Cooldown"), FUWPropertyValue::FromFloat(0.5f));
	TemplateProps.Add(TEXT("SwitchType"), FUWPropertyValue::FromString(TEXT("Toggle")));
	Doc.Actors.Add(MakeTemplate(TEXT("Tmpl_Switch"), TEXT("/Script/UWObjects.UWSwitch"), TemplateProps));

	// Instance overrides Cooldown to 2.0
	FUWActorRecord Instance = MakeInstance(TEXT("Switch_2"), TEXT("Tmpl_Switch"));
	Instance.Properties.Add(TEXT("Cooldown"), FUWPropertyValue::FromFloat(2.0f));
	Doc.Actors.Add(Instance);

	FUWTemplateResolver::ResolveAll(Doc);

	const FUWActorRecord* Resolved = Doc.FindActor(TEXT("Switch_2"));
	TestNotNull(TEXT("Instance found"), Resolved);
	if (!Resolved) return false;

	// Instance override wins
	TestTrue(TEXT("Cooldown overridden"),
		FMath::IsNearlyEqual(Resolved->Properties[TEXT("Cooldown")].GetFloat(), 2.0f));
	// Template value preserved for non-overridden properties
	TestEqual(TEXT("SwitchType inherited"), Resolved->Properties[TEXT("SwitchType")].GetString(), TEXT("Toggle"));

	return true;
}

// ============================================================================
// Test: Relative modifier (+10 to Health)
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTemplateRelativeModifier,
	"UEWorlds.Creator.Template.RelativeModifier",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTemplateRelativeModifier::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;

	TMap<FString, FUWPropertyValue> TemplateProps;
	TemplateProps.Add(TEXT("Health"), FUWPropertyValue::FromFloat(100.0f));
	TemplateProps.Add(TEXT("Speed"), FUWPropertyValue::FromFloat(600.0f));
	Doc.Actors.Add(MakeTemplate(TEXT("Tmpl_Enemy"), TEXT("/Script/UWAI.UWAIAgent"), TemplateProps));

	// Instance adds +25 to Health via relative modifier
	FUWActorRecord Instance = MakeInstance(TEXT("Enemy_1"), TEXT("Tmpl_Enemy"));
	Instance.RelativeModifiers.Add(TEXT("Health"), 25.0f);
	Doc.Actors.Add(Instance);

	FUWTemplateResolver::ResolveAll(Doc);

	const FUWActorRecord* Resolved = Doc.FindActor(TEXT("Enemy_1"));
	TestNotNull(TEXT("Instance found"), Resolved);
	if (!Resolved) return false;

	TestTrue(TEXT("Health = 100 + 25 = 125"),
		FMath::IsNearlyEqual(Resolved->Properties[TEXT("Health")].GetFloat(), 125.0f));
	TestTrue(TEXT("Speed unchanged"),
		FMath::IsNearlyEqual(Resolved->Properties[TEXT("Speed")].GetFloat(), 600.0f));
	// Modifier maps should be cleared after resolution
	TestEqual(TEXT("RelativeModifiers cleared"), Resolved->RelativeModifiers.Num(), 0);

	return true;
}

// ============================================================================
// Test: Proportional modifier (x1.5 to Speed)
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTemplateProportionalModifier,
	"UEWorlds.Creator.Template.ProportionalModifier",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTemplateProportionalModifier::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;

	TMap<FString, FUWPropertyValue> TemplateProps;
	TemplateProps.Add(TEXT("Speed"), FUWPropertyValue::FromFloat(600.0f));
	Doc.Actors.Add(MakeTemplate(TEXT("Tmpl_Runner"), TEXT("/Script/UWAI.UWAIAgent"), TemplateProps));

	FUWActorRecord Instance = MakeInstance(TEXT("Runner_1"), TEXT("Tmpl_Runner"));
	Instance.ProportionalModifiers.Add(TEXT("Speed"), 1.5f);
	Doc.Actors.Add(Instance);

	FUWTemplateResolver::ResolveAll(Doc);

	const FUWActorRecord* Resolved = Doc.FindActor(TEXT("Runner_1"));
	TestNotNull(TEXT("Instance found"), Resolved);
	if (!Resolved) return false;

	TestTrue(TEXT("Speed = 600 * 1.5 = 900"),
		FMath::IsNearlyEqual(Resolved->Properties[TEXT("Speed")].GetFloat(), 900.0f));
	TestEqual(TEXT("ProportionalModifiers cleared"), Resolved->ProportionalModifiers.Num(), 0);

	return true;
}

// ============================================================================
// Test: Extend and delete tags
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTemplateTagModifiers,
	"UEWorlds.Creator.Template.ExtendDeleteTags",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTemplateTagModifiers::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;

	FUWActorRecord Template;
	Template.ActorID = TEXT("Tmpl_Tagged");
	Template.bIsTemplate = true;
	Template.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
	Template.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Active"))));
	Template.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Disabled"))));
	Doc.Actors.Add(Template);

	FUWActorRecord Instance = MakeInstance(TEXT("Tagged_1"), TEXT("Tmpl_Tagged"));
	// Extend: add a new tag (a declared one — RequestGameplayTag ensures on an unknown name)
	Instance.ExtendTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Inactive"))));
	// Delete: remove Locked tag
	Instance.DeleteTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Disabled"))));
	Doc.Actors.Add(Instance);

	FUWTemplateResolver::ResolveAll(Doc);

	const FUWActorRecord* Resolved = Doc.FindActor(TEXT("Tagged_1"));
	TestNotNull(TEXT("Instance found"), Resolved);
	if (!Resolved) return false;

	TestTrue(TEXT("Active tag preserved"),
		Resolved->Tags.HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Active")))));
	TestTrue(TEXT("Inactive tag added"),
		Resolved->Tags.HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Inactive")))));
	TestFalse(TEXT("Disabled tag removed"),
		Resolved->Tags.HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Disabled")))));

	// Extend/Delete containers cleared
	TestTrue(TEXT("ExtendTags cleared"), Resolved->ExtendTags.IsEmpty());
	TestTrue(TEXT("DeleteTags cleared"), Resolved->DeleteTags.IsEmpty());

	return true;
}

// ============================================================================
// Test: Chained templates (A inherits B inherits C)
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTemplateChainedInheritance,
	"UEWorlds.Creator.Template.ChainedInheritance",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTemplateChainedInheritance::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;

	// Root template C: base enemy with Health=100, Speed=300
	TMap<FString, FUWPropertyValue> PropsC;
	PropsC.Add(TEXT("Health"), FUWPropertyValue::FromFloat(100.0f));
	PropsC.Add(TEXT("Speed"), FUWPropertyValue::FromFloat(300.0f));
	Doc.Actors.Add(MakeTemplate(TEXT("Tmpl_BaseEnemy"), TEXT("/Script/UWAI.UWAIAgent"), PropsC));

	// Mid template B: fast enemy — inherits C, overrides Speed=600
	FUWActorRecord TmplB = MakeTemplate(TEXT("Tmpl_FastEnemy"), TEXT("/Script/UWAI.UWAIAgent"));
	TmplB.TemplateID = TEXT("Tmpl_BaseEnemy");
	TmplB.Properties.Add(TEXT("Speed"), FUWPropertyValue::FromFloat(600.0f));
	Doc.Actors.Add(TmplB);

	// Instance A: inherits B (fast enemy), adds +50 Health via relative modifier
	FUWActorRecord Instance = MakeInstance(TEXT("FastEnemy_1"), TEXT("Tmpl_FastEnemy"));
	Instance.RelativeModifiers.Add(TEXT("Health"), 50.0f);
	Doc.Actors.Add(Instance);

	FUWTemplateResolver::ResolveAll(Doc);

	const FUWActorRecord* Resolved = Doc.FindActor(TEXT("FastEnemy_1"));
	TestNotNull(TEXT("Instance found"), Resolved);
	if (!Resolved) return false;

	// Health: from root C (100) + relative (+50) = 150
	TestTrue(TEXT("Health = 100 + 50 = 150"),
		FMath::IsNearlyEqual(Resolved->Properties[TEXT("Health")].GetFloat(), 150.0f));
	// Speed: overridden by B = 600
	TestTrue(TEXT("Speed = 600 (from mid template)"),
		FMath::IsNearlyEqual(Resolved->Properties[TEXT("Speed")].GetFloat(), 600.0f));
	// ClassPath from root
	TestEqual(TEXT("ClassPath from root"), Resolved->ClassPath, FString(TEXT("/Script/UWAI.UWAIAgent")));

	return true;
}

// ============================================================================
// Test: Circular reference detection
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTemplateCircularReference,
	"UEWorlds.Creator.Template.CircularReferenceHandled",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTemplateCircularReference::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;

	// Create circular reference: A -> B -> A
	FUWActorRecord TmplA = MakeTemplate(TEXT("Tmpl_A"), TEXT("/Script/UWObjects.UWSwitch"));
	TmplA.TemplateID = TEXT("Tmpl_B");
	Doc.Actors.Add(TmplA);

	FUWActorRecord TmplB = MakeTemplate(TEXT("Tmpl_B"), TEXT("/Script/UWObjects.UWDoor"));
	TmplB.TemplateID = TEXT("Tmpl_A");
	Doc.Actors.Add(TmplB);

	FUWActorRecord Instance = MakeInstance(TEXT("Circular_1"), TEXT("Tmpl_A"));
	Doc.Actors.Add(Instance);

	// Should not infinite loop — just resolve what it can
	FUWTemplateResolver::ResolveAll(Doc);

	const FUWActorRecord* Resolved = Doc.FindActor(TEXT("Circular_1"));
	TestNotNull(TEXT("Instance resolved despite circular ref"), Resolved);
	// Should have gotten some class from the chain
	TestFalse(TEXT("ClassPath is not empty"), Resolved->ClassPath.IsEmpty());

	return true;
}

// ============================================================================
// Test: Missing template reference
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTemplateMissingRef,
	"UEWorlds.Creator.Template.MissingTemplateGraceful",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTemplateMissingRef::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;

	// Instance references a nonexistent template
	FUWActorRecord Instance = MakeInstance(TEXT("Orphan_1"), TEXT("Tmpl_DoesNotExist"), FVector(50, 50, 0));
	Instance.ClassPath = TEXT("/Script/UWObjects.UWSwitch");
	Doc.Actors.Add(Instance);

	// Should not crash
	FUWTemplateResolver::ResolveAll(Doc);

	const FUWActorRecord* Resolved = Doc.FindActor(TEXT("Orphan_1"));
	TestNotNull(TEXT("Instance survives missing template"), Resolved);
	if (!Resolved) return false;

	// Instance data preserved since template couldn't be found
	TestEqual(TEXT("ClassPath preserved"), Resolved->ClassPath, FString(TEXT("/Script/UWObjects.UWSwitch")));
	TestTrue(TEXT("Location preserved"), Resolved->Location.Equals(FVector(50, 50, 0), 0.01f));

	return true;
}

// ============================================================================
// Test: Templates not removed from document
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTemplateNotRemoved,
	"UEWorlds.Creator.Template.TemplatesPreservedInArray",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTemplateNotRemoved::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;

	Doc.Actors.Add(MakeTemplate(TEXT("Tmpl_A"), TEXT("/Script/UWObjects.UWSwitch")));
	Doc.Actors.Add(MakeInstance(TEXT("Instance_1"), TEXT("Tmpl_A")));

	const int32 OriginalCount = Doc.Actors.Num();
	FUWTemplateResolver::ResolveAll(Doc);

	TestEqual(TEXT("Actor count unchanged"), Doc.Actors.Num(), OriginalCount);

	// Template still in array
	const FUWActorRecord* Tmpl = Doc.FindActor(TEXT("Tmpl_A"));
	TestNotNull(TEXT("Template still present"), Tmpl);
	if (Tmpl)
	{
		TestTrue(TEXT("Template flag still set"), Tmpl->bIsTemplate);
	}

	return true;
}

// ============================================================================
// Test: Component merge across template and instance
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTemplateComponentMerge,
	"UEWorlds.Creator.Template.ComponentMerge",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTemplateComponentMerge::RunTest(const FString& Parameters)
{
	FUWWorldDocument Doc;

	// Template with a mesh component
	FUWActorRecord Template;
	Template.ActorID = TEXT("Tmpl_WithComp");
	Template.bIsTemplate = true;
	Template.ClassPath = TEXT("/Script/UWObjects.UWSwitch");

	FUWComponentRecord MeshComp;
	MeshComp.ComponentName = TEXT("MeshComp");
	MeshComp.ComponentClass = TEXT("StaticMeshComponent");
	MeshComp.Properties.Add(TEXT("Material"), FUWPropertyValue::FromString(TEXT("DefaultMat")));
	MeshComp.Properties.Add(TEXT("Mesh"), FUWPropertyValue::FromString(TEXT("SM_Cube")));
	Template.Components.Add(MeshComp);
	Doc.Actors.Add(Template);

	// Instance overrides Material, inherits Mesh
	FUWActorRecord Instance = MakeInstance(TEXT("Comp_1"), TEXT("Tmpl_WithComp"));
	FUWComponentRecord OverrideComp;
	OverrideComp.ComponentName = TEXT("MeshComp");
	OverrideComp.Properties.Add(TEXT("Material"), FUWPropertyValue::FromString(TEXT("RedMat")));
	Instance.Components.Add(OverrideComp);
	Doc.Actors.Add(Instance);

	FUWTemplateResolver::ResolveAll(Doc);

	const FUWActorRecord* Resolved = Doc.FindActor(TEXT("Comp_1"));
	TestNotNull(TEXT("Instance found"), Resolved);
	if (!Resolved) return false;

	TestEqual(TEXT("One component"), Resolved->Components.Num(), 1);
	if (Resolved->Components.Num() > 0)
	{
		const FUWComponentRecord& Comp = Resolved->Components[0];
		TestEqual(TEXT("Component name"), Comp.ComponentName, FString(TEXT("MeshComp")));
		TestEqual(TEXT("Material overridden"), Comp.Properties[TEXT("Material")].GetString(), TEXT("RedMat"));
		TestEqual(TEXT("Mesh inherited"), Comp.Properties[TEXT("Mesh")].GetString(), TEXT("SM_Cube"));
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
