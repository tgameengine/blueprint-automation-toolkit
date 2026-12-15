// Copyright 2026 AkaSoft. All Rights Reserved.

#include "Services/BlueprintComponentAttachment.h"

#include "Components/SceneComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "GameFramework/Actor.h"
#include "UObject/UnrealType.h"

namespace BAT::Components
{
	namespace
	{
		struct FComponentRef
		{
			USCS_Node* Node = nullptr;
			UActorComponent* Template = nullptr;

			FName Name() const { return Node ? Node->GetVariableName() : Template->GetFName(); }
		};

		void ForEachComponent(UBlueprint* Blueprint, bool bIncludeInherited, TFunctionRef<void(FComponentRef)> Visit)
		{
			if (!Blueprint || !Blueprint->SimpleConstructionScript)
			{
				return;
			}

			auto* Generated = Cast<UBlueprintGeneratedClass>(Blueprint->GeneratedClass);
			auto VisitScript = [&](USimpleConstructionScript* Script)
			{
				if (!Script) return;
				for (USCS_Node* Node : Script->GetAllNodes())
				{
					if (Node && Node->ComponentTemplate)
					{
						Visit({Node, Generated ? Node->GetActualComponentTemplate(Generated) : Node->ComponentTemplate.Get()});
					}
				}
			};

			VisitScript(Blueprint->SimpleConstructionScript);
			if (!bIncludeInherited) return;

			for (auto* Base = Cast<UBlueprintGeneratedClass>(Blueprint->ParentClass); Base;
				Base = Cast<UBlueprintGeneratedClass>(Base->GetSuperClass()))
			{
				VisitScript(Base->SimpleConstructionScript);
			}

			if (AActor* CDO = Generated ? Cast<AActor>(Generated->GetDefaultObject()) : nullptr)
			{
				for (UActorComponent* Component : CDO->GetComponents())
				{
					if (Component && Component->CreationMethod == EComponentCreationMethod::Native && Component->IsA<USceneComponent>())
					{
						Visit({nullptr, Component});
					}
				}
			}
		}

		FComponentRef FindComponent(UBlueprint* Blueprint, FName Name)
		{
			FComponentRef Result;
			if (!Blueprint || Name.IsNone()) return Result;

			// Native property names (e.g. ACharacter::Mesh) can differ from their subobject names.
			// Accept an alias only if the object is also a native component of this CDO.
			auto* Generated = Blueprint->GeneratedClass.Get();
			const FObjectPropertyBase* Property = Generated ? FindFProperty<FObjectPropertyBase>(Generated, Name) : nullptr;
			UObject* Alias = Property && Property->ArrayDim == 1 && Property->PropertyClass->IsChildOf(USceneComponent::StaticClass())
				? Property->GetObjectPropertyValue_InContainer(Generated->GetDefaultObject()) : nullptr;
			ForEachComponent(Blueprint, true, [&](FComponentRef Ref)
			{
				if (!Result.Template && (Ref.Name() == Name || (!Ref.Node && Ref.Template == Alias)))
				{
					Result = Ref;
				}
			});
			return Result;
		}

		FComponentInfo Describe(UBlueprint* Blueprint, FComponentRef Ref)
		{
			FComponentInfo Info;
			Info.Name = Ref.Name();
			Info.Class = Ref.Template->GetClass();
			Info.bInherited = !Ref.Node || Ref.Node->GetSCS() != Blueprint->SimpleConstructionScript;
			if (USCS_Node* Node = Ref.Node)
			{
				Info.Socket = Node->AttachToName;
				if (USCS_Node* LocalParent = Node->GetSCS()->FindParentNode(Node))
				{
					Info.Parent = LocalParent->GetVariableName();
					Info.ParentSource = Info.bInherited ? TEXT("inherited") : TEXT("local");
				}
				else if (!Node->ParentComponentOrVariableName.IsNone())
				{
					Info.Parent = Node->ParentComponentOrVariableName;
					Info.ParentSource = Node->bIsParentComponentNative ? TEXT("native") : TEXT("inherited");
				}
			}
			else if (auto* Native = Cast<USceneComponent>(Ref.Template))
			{
				if (USceneComponent* Parent = Native->GetAttachParent())
				{
					Info.Parent = Parent->GetFName();
					Info.Socket = Native->GetAttachSocketName();
					Info.ParentSource = TEXT("native");
				}
			}
			return Info;
		}
	}

	void VisitComponents(UBlueprint* Blueprint, bool bIncludeInherited, TFunctionRef<void(const FComponentInfo&)> Visit)
	{
		ForEachComponent(Blueprint, bIncludeInherited, [&](FComponentRef Ref) { Visit(Describe(Blueprint, Ref)); });
	}

	bool GetAttachment(UBlueprint* Blueprint, FName ChildName, FName& OutParent, FName& OutSocket, FString& OutError)
	{
		OutError.Reset();
		OutParent = OutSocket = NAME_None;
		const FComponentRef Ref = FindComponent(Blueprint, ChildName);
		if (!Cast<USceneComponent>(Ref.Template))
		{
			OutError = TEXT("component_not_found");
			return false;
		}
		const FComponentInfo Info = Describe(Blueprint, Ref);
		OutParent = Info.Parent;
		OutSocket = Info.Socket;
		return true;
	}

	bool FAttachmentTarget::Resolve(UBlueprint* Blueprint, USCS_Node* Child, FName ParentName, FName SocketName, FString& OutError)
	{
		OutError.Reset();
		if (!Blueprint || !Blueprint->SimpleConstructionScript || !Cast<UBlueprintGeneratedClass>(Blueprint->GeneratedClass))
		{
			OutError = TEXT("invalid_blueprint");
			return false;
		}
		const FComponentRef Ref = FindComponent(Blueprint, ParentName);
		auto* Scene = Cast<USceneComponent>(Ref.Template);
		if (!Scene)
		{
			OutError = ParentName.IsNone() ? TEXT("attach_parent_required") : TEXT("attach_parent_not_found");
			return false;
		}
		// RemoveNode only removes one entry from AllNodes. A stale descendant
		// can still be found by name, so require a path to a real SCS root.
		if (Child && !Child->IsRootNode() && !Child->GetSCS()->FindParentNode(Child))
		{
			OutError = TEXT("attach_orphan_child");
			return false;
		}
		if (Ref.Node)
		{
			USimpleConstructionScript* Script = Ref.Node->GetSCS();
			int32 Remaining = Script->GetAllNodes().Num();
			for (USCS_Node* Ancestor = Ref.Node; ; Ancestor = Script->FindParentNode(Ancestor))
			{
				if (!Ancestor)
				{
					OutError = TEXT("attach_orphan_parent");
					return false;
				}
				if (Ancestor == Child || --Remaining < 0)
				{
					OutError = TEXT("attach_cycle");
					return false;
				}
				if (Ancestor->IsRootNode())
				{
					if (!Ancestor->ParentComponentOrVariableName.IsNone() && !Ancestor->GetParentComponentTemplate(Blueprint))
					{
						OutError = TEXT("attach_orphan_parent");
						return false;
					}
					break;
				}
			}
		}
		if (!SocketName.IsNone() && !Scene->DoesSocketExist(SocketName))
		{
			OutError = TEXT("attach_socket_not_found");
			return false;
		}
		ParentNode = Ref.Node;
		Parent = Scene;
		Socket = SocketName;
		return true;
	}

	bool FAttachmentTarget::Apply(UBlueprint* Blueprint, USCS_Node* Child) const
	{
		check(Parent && Child && Child->GetSCS() == Blueprint->SimpleConstructionScript);
		USimpleConstructionScript* Script = Child->GetSCS();
		const bool bLocal = ParentNode && ParentNode->GetSCS() == Script;
		const bool bSameParent = bLocal
			? ParentNode->GetChildNodes().Contains(Child)
			: Child->IsRootNode() && Child->GetParentComponentTemplate(Blueprint) == Parent;
		if (bSameParent && Child->AttachToName == Socket)
		{
			return false;
		}

		Blueprint->Modify();
		Script->Modify();
		Child->Modify();
		if (!bSameParent)
		{
			// A local attachment is an edge in this SCS tree. External references are
			// stored on root nodes, never on templates in an ancestor's SCS.
			if (Child->IsRootNode() || Script->FindParentNode(Child))
			{
				Script->RemoveNode(Child, false);
			}
			if (bLocal)
			{
				ParentNode->AddChildNode(Child);
			}
			else
			{
				Script->AddNode(Child);
				if (ParentNode) Child->SetParent(ParentNode);
				else Child->SetParent(Parent);
			}
		}
		Child->AttachToName = Socket;
		return true;
	}

	bool SetAttachment(UBlueprint* Blueprint, FName ChildName, FName ParentName, FName SocketName,
		FString& OutError, bool* bOutChanged)
	{
		if (bOutChanged) *bOutChanged = false;
		USCS_Node* Child = Blueprint && Blueprint->SimpleConstructionScript
			? Blueprint->SimpleConstructionScript->FindSCSNode(ChildName) : nullptr;
		if (!Child || !Cast<USceneComponent>(Child->ComponentTemplate))
		{
			OutError = TEXT("component_not_found");
			return false;
		}
		FAttachmentTarget Target;
		if (!Target.Resolve(Blueprint, Child, ParentName, SocketName, OutError)) return false;
		const bool bChanged = Target.Apply(Blueprint, Child);
		if (bOutChanged) *bOutChanged = bChanged;
		return true;
	}
}
