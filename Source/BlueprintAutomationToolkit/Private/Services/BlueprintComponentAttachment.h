// Copyright 2026 AkaSoft. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class USCS_Node;
class USceneComponent;

namespace BAT::Components
{
	// Resolve before modifying the SCS, including before a components.add allocates a node.
	struct FAttachmentTarget
	{
		USCS_Node* ParentNode = nullptr;
		USceneComponent* Parent = nullptr;
		FName Socket;

		bool Resolve(UBlueprint* Blueprint, USCS_Node* Child, FName ParentName, FName SocketName, FString& OutError);
		bool Apply(UBlueprint* Blueprint, USCS_Node* Child) const;
	};

	bool SetAttachment(UBlueprint* Blueprint, FName ChildName, FName ParentName, FName SocketName,
		FString& OutError, bool* bOutChanged = nullptr);
	bool GetAttachment(UBlueprint* Blueprint, FName ChildName, FName& OutParent, FName& OutSocket, FString& OutError);

	struct FComponentInfo
	{
		FName Name;
		UClass* Class = nullptr;
		FName Parent;
		FName Socket;
		const TCHAR* ParentSource = TEXT("");
		bool bInherited = false;
	};

	void VisitComponents(UBlueprint* Blueprint, bool bIncludeInherited, TFunctionRef<void(const FComponentInfo&)> Visit);
}
