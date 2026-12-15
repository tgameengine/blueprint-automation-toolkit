// Copyright 2026 AkaSoft. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "BATComponentLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "GameFramework/Character.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "PreviewScene.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBATComponentAttachmentSpawnTest,
	"BlueprintAutomationToolkit.Blueprint.Components.AttachmentSpawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBATComponentAttachmentSpawnTest::RunTest(const FString& Parameters)
{
	const FName Name = MakeUniqueObjectName(GetTransientPackage(), UBlueprint::StaticClass(), TEXT("BAT_AttachmentSpawn"));
	UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(ACharacter::StaticClass(), GetTransientPackage(), Name,
		BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass(), NAME_None);
	if (!TestNotNull(TEXT("Character Blueprint created"), BP)
		|| !TestNotNull(TEXT("Construction script exists"), BP->SimpleConstructionScript.Get()))
	{
		return false;
	}

	const FName ChildName(TEXT("ToolMount"));
	const FName MeshName(TEXT("Mesh"));
	USCS_Node* Node = BP->SimpleConstructionScript->CreateNode(UStaticMeshComponent::StaticClass(), ChildName);
	if (!TestNotNull(TEXT("Tool component created"), Node))
	{
		return false;
	}
	BP->SimpleConstructionScript->AddNode(Node);
	const auto First = UBATComponentLibrary::SetAttachment(BP, ChildName, MeshName);
	if (!TestTrue(TEXT("The new parent was applied"), First.bSuccess && First.bChanged))
	{
		AddError(First.Error);
		return false;
	}
	const auto Repeat = UBATComponentLibrary::SetAttachment(BP, ChildName, MeshName);
	TestTrue(TEXT("Repeating the operation is a no-op"), Repeat.bSuccess && !Repeat.bChanged);
	const auto Rejected = UBATComponentLibrary::SetAttachment(BP, ChildName, MeshName, TEXT("MissingSocket"));
	TestTrue(TEXT("Missing socket reports a failure"), !Rejected.bSuccess && !Rejected.bChanged && !Rejected.Error.IsEmpty());

	FKismetEditorUtilities::CompileBlueprint(BP);
	if (!TestTrue(TEXT("The character compiled"), BP->Status != BS_Error && BP->GeneratedClass != nullptr))
	{
		return false;
	}
	const auto Readback = UBATComponentLibrary::GetAttachment(BP, ChildName);
	TestTrue(TEXT("Original parent survives rejection and compilation"), Readback.bSuccess
		&& Readback.ParentName == First.ParentName && !Readback.ParentName.IsEmpty() && Readback.SocketName.IsEmpty());

	FPreviewScene Preview(FPreviewScene::ConstructionValues().SetCreateDefaultLighting(false).SetTransactional(false));
	ACharacter* Instance = Preview.GetWorld()->SpawnActor<ACharacter>(BP->GeneratedClass);
	if (!TestNotNull(TEXT("Character spawned in the preview world"), Instance))
	{
		return false;
	}
	const UStaticMeshComponent* Mount = Instance->FindComponentByClass<UStaticMeshComponent>();
	return TestTrue(TEXT("Spawned tool follows the native skeletal mesh"), Mount && Mount->GetAttachParent() == Instance->GetMesh());
}

#endif
