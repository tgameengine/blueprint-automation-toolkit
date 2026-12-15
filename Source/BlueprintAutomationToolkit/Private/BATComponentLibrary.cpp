// Copyright 2026 AkaSoft. All Rights Reserved.

#include "BATComponentLibrary.h"

#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "ScopedTransaction.h"
#include "Services/BlueprintComponentAttachment.h"

namespace
{
	bool ValidateAttachmentTarget(UBlueprint* Blueprint, FName ChildName, FString& Error)
	{
		if (!IsInGameThread() || !GEditor)
		{
			Error = TEXT("editor_game_thread_required");
		}
		else if (!IsValid(Blueprint) || !Blueprint->SimpleConstructionScript)
		{
			Error = TEXT("no_simple_construction_script");
		}
		else if (!IsValid(Cast<UBlueprintGeneratedClass>(Blueprint->GeneratedClass)))
		{
			Error = TEXT("blueprint_generated_class_required");
		}
		else if (ChildName.IsNone())
		{
			Error = TEXT("component_name_required");
		}
		return Error.IsEmpty();
	}
}

FBATComponentAttachmentResult UBATComponentLibrary::GetAttachment(UBlueprint* Blueprint, FName ChildName)
{
	FBATComponentAttachmentResult Result;
	FName Parent, Socket;
	if (ValidateAttachmentTarget(Blueprint, ChildName, Result.Error)
		&& BAT::Components::GetAttachment(Blueprint, ChildName, Parent, Socket, Result.Error))
	{
		Result.bSuccess = true;
		if (!Parent.IsNone())
		{
			Result.ParentName = Parent.ToString();
		}
		if (!Socket.IsNone())
		{
			Result.SocketName = Socket.ToString();
		}
	}
	return Result;
}

FBATComponentAttachmentResult UBATComponentLibrary::SetAttachment(UBlueprint* Blueprint, FName ChildName, FName ParentName, FName SocketName)
{
	FBATComponentAttachmentResult Result;
	if (!ValidateAttachmentTarget(Blueprint, ChildName, Result.Error))
	{
		return Result;
	}
	if (GEditor->PlayWorld)
	{
		Result.Error = TEXT("cannot_edit_during_pie");
		return Result;
	}
	if (ParentName.IsNone())
	{
		Result.Error = TEXT("attach_parent_required");
		return Result;
	}

	FScopedTransaction Transaction(NSLOCTEXT("BlueprintAutomationToolkit", "SetComponentAttachment", "Set Blueprint component attachment"));
	bool bChanged = false;
	if (!BAT::Components::SetAttachment(Blueprint, ChildName, ParentName, SocketName, Result.Error, &bChanged))
	{
		Transaction.Cancel();
		return Result;
	}
	if (bChanged)
	{
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	}
	else
	{
		Transaction.Cancel();
	}
	Result = GetAttachment(Blueprint, ChildName);
	Result.bChanged = bChanged;
	return Result;
}
