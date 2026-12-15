// Copyright 2026 AkaSoft. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "BlueprintAutomationToolkitModule.h"
#include "Components/SceneComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "GameFramework/Character.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Services/BlueprintComponentAttachment.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBATComponentAttachmentsTest, "BlueprintAutomationToolkit.Blueprint.ComponentAttachments",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBATComponentAttachmentsTest::RunTest(const FString& Parameters)
{
	auto MakeBlueprint = [](UClass* Base)
	{
		const FName Name = MakeUniqueObjectName(GetTransientPackage(), UBlueprint::StaticClass(), TEXT("BAT_AttachmentTest"));
		return FKismetEditorUtilities::CreateBlueprint(Base, GetTransientPackage(), Name, BPTYPE_Normal,
			UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass(), NAME_None);
	};

	FBlueprintAutomationToolkitModule Module;
	TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	auto Patch = [&](UBlueprint* Blueprint, const TCHAR* Ops, const FString& ExpectedError = FString())
	{
		TSharedPtr<FJsonObject> Body;
		const FString Json = FString::Printf(TEXT("{\"ops\":[%s]}"), Ops);
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Body)) return false;
		Body->SetStringField(TEXT("blueprint"), Blueprint->GetPathName());
		TArray<TSharedPtr<FJsonValue>> Errors;
		int32 TotalInstances = 0;
		const bool bOk = Module.Test_ExecuteBlueprintPatch(Body, true, TotalInstances, Result, Errors);
		if (ExpectedError.IsEmpty()) return bOk && Errors.IsEmpty();
		return !bOk && Errors.Num() == 1 && Errors[0]->AsObject()->GetStringField(TEXT("error")) == ExpectedError;
	};

	UBlueprint* Base = MakeBlueprint(ACharacter::StaticClass());
	if (!TestNotNull(TEXT("Base Blueprint"), Base)
		|| !TestTrue(TEXT("Attach to native Mesh by property name"), Patch(Base,
			TEXT(R"({"op":"components.add","name":"BaseMount","class":"SceneComponent","attach_parent":"Mesh"},{"op":"compile"})"))))
	{
		return false;
	}

	UBlueprint* Child = MakeBlueprint(Base->GeneratedClass);
	if (!TestNotNull(TEXT("Child Blueprint"), Child)
		|| !TestTrue(TEXT("Attach to inherited SCS then local SCS"), Patch(Child,
			TEXT(R"({"op":"components.add","name":"Handle","class":"SceneComponent","attach_parent":"BaseMount"},)")
			TEXT(R"({"op":"components.add","name":"Lamp","class":"StaticMeshComponent","attach_parent":"Handle"},)")
			TEXT(R"({"op":"components.list","include_inherited":true},{"op":"compile"})"))))
	{
		return false;
	}

	USimpleConstructionScript* Script = Child->SimpleConstructionScript;
	USCS_Node* Handle = Script->FindSCSNode(TEXT("Handle"));
	USCS_Node* Lamp = Script->FindSCSNode(TEXT("Lamp"));
	if (!TestNotNull(TEXT("Handle node"), Handle) || !TestNotNull(TEXT("Lamp node"), Lamp)) return false;
	TestTrue(TEXT("Inherited parent is an external reference"), Handle->IsRootNode()
		&& Handle->ParentComponentOrVariableName == TEXT("BaseMount") && !Handle->bIsParentComponentNative);
	TestTrue(TEXT("Local parent owns the child"), Script->FindParentNode(Lamp) == Handle && !Lamp->IsRootNode());
	TMap<FString, FString> Sources;
	for (const auto& Entry : Result->GetArrayField(TEXT("components_list")))
	{
		const auto& Object = Entry->AsObject();
		Sources.Add(Object->GetStringField(TEXT("name")), Object->GetStringField(TEXT("parent_source")));
	}
	TestEqual(TEXT("Native parent"), Sources.FindRef(TEXT("BaseMount")), FString(TEXT("native")));
	TestEqual(TEXT("Inherited parent"), Sources.FindRef(TEXT("Handle")), FString(TEXT("inherited")));
	TestEqual(TEXT("Local parent"), Sources.FindRef(TEXT("Lamp")), FString(TEXT("local")));

	bool bChanged = true;
	FString Error;
	TestTrue(TEXT("Repeated local attachment is a no-op"), BAT::Components::SetAttachment(Child, TEXT("Lamp"), TEXT("Handle"), NAME_None, Error, &bChanged) && !bChanged);
	TestTrue(TEXT("Reject self-attachment"), Patch(Child,
		TEXT(R"({"op":"components.set","name":"Handle","attach_parent":"Handle"})"), TEXT("attach_cycle")));
	TestTrue(TEXT("Reject cycles"), Patch(Child,
		TEXT(R"({"op":"components.set","name":"Handle","attach_parent":"Lamp"})"), TEXT("attach_cycle")));
	TestTrue(TEXT("Reject missing socket"), Patch(Child,
		TEXT(R"({"op":"components.set","name":"Lamp","attach_socket_name":"NoSuchSocket"})"), TEXT("attach_socket_not_found")));
	TestTrue(TEXT("Reject missing parent before adding a node"), Patch(Child,
		TEXT(R"({"op":"components.add","name":"Bad","class":"SceneComponent","attach_parent":"Missing"})"), TEXT("attach_parent_not_found")));
	TestTrue(TEXT("Reject a socket that doesn't exist before creating a node"), Patch(Child,
		TEXT(R"({"op":"components.add","name":"Bad","class":"SceneComponent","attach_parent":"Handle","attach_socket_name":"Missing"})"),
		TEXT("attach_socket_not_found")));
	TestTrue(TEXT("Reject conflicting inherited name"), Patch(Child,
		TEXT(R"({"op":"components.add","name":"BaseMount","class":"SceneComponent","attach_parent":"Mesh"})"),
		TEXT("component_already_exists")));
	TestTrue(TEXT("Reject a mixed transform and attachment edit"), Patch(Child,
		TEXT(R"({"op":"components.set","name":"Lamp","attach_parent":"Mesh","relative_location":[33,22,11],"relative_scale3d":[1]})"),
		TEXT("invalid_relative_scale3d")));
	TestTrue(TEXT("Rejected edit leaves template unchanged"),
		CastChecked<USceneComponent>(Lamp->ComponentTemplate)->GetRelativeLocation().IsZero());
	TestTrue(TEXT("Invalid edits preserve topology"), !Script->FindSCSNode(TEXT("Bad")) && Script->FindParentNode(Lamp) == Handle
		&& Handle->IsRootNode() && Lamp->AttachToName.IsNone());

	TestTrue(TEXT("Local to native attachment"), Patch(Child,
		TEXT(R"({"op":"components.set","name":"Lamp","attach_parent":"CharacterMesh0"},{"op":"compile"})")));
	TestTrue(TEXT("Moved off previous parent"), Lamp->IsRootNode() && Lamp->bIsParentComponentNative && !Script->FindParentNode(Lamp));
	TestTrue(TEXT("Native back to local"), Patch(Child,
		TEXT(R"({"op":"components.set","name":"Lamp","attach_parent":"Handle"},{"op":"compile"})")));
	TestTrue(TEXT("One local edge after compile"), Handle->GetChildNodes().Num() == 1 && Script->FindParentNode(Lamp) == Handle
		&& Lamp->ParentComponentOrVariableName.IsNone() && !Lamp->IsRootNode());
	TestTrue(TEXT("Create a local destination"), Patch(Child,
		TEXT(R"({"op":"components.add","name":"Support","class":"SceneComponent","attach_parent":"Mesh"})")));
	USCS_Node* Support = Script->FindSCSNode(TEXT("Support"));
	if (!TestNotNull(TEXT("Support node"), Support)) return false;
	TestTrue(TEXT("Move whole subtree from inherited to local parent"), Patch(Child,
		TEXT(R"({"op":"components.set","name":"Handle","attach_parent":"Support"},{"op":"compile"})")));
	TestTrue(TEXT("Subtree retained exactly once"), Script->FindParentNode(Handle) == Support
		&& Script->FindParentNode(Lamp) == Handle && Script->GetAllNodes().Num() == 3);
	TestTrue(TEXT("Reject cycle through a grandchild"), Patch(Child,
		TEXT(R"({"op":"components.set","name":"Support","attach_parent":"Lamp"})"), TEXT("attach_cycle")));
	TestTrue(TEXT("Remove an intermediate parent"), Patch(Child,
		TEXT(R"({"op":"components.remove","name":"Handle"},{"op":"compile"})")));
	TestTrue(TEXT("Promotion avoids orphaned children"), Script->FindParentNode(Lamp) == Support && Script->GetAllNodes().Num() == 2);

	// Simulate an orphan in an old asset. RemoveNode keeps the descendants in AllNodes.
	Script->RemoveNode(Support, false);
	TestTrue(TEXT("Reject unreachable attachment target"), Patch(Child,
		TEXT(R"({"op":"components.add","name":"Bad","class":"SceneComponent","attach_parent":"Lamp"})"),
		TEXT("attach_orphan_parent")));
	Script->AddNode(Support);
	TestTrue(TEXT("Base Blueprint unaffected"), Base->SimpleConstructionScript->FindSCSNode(TEXT("BaseMount"))->GetChildNodes().IsEmpty());
	return true;
}

#endif
