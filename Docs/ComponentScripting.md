# Local Blueprint component attachments

Use **BAT Component Library** from an Editor Utility Blueprint or Unreal Editor Python. The library uses the same attachment resolver as BAT's component operations. It does not start an HTTP listener or change server permissions.

Pass a Blueprint asset. The child must be a scene component declared in that Blueprint's Components tree. The parent may be another local component, an inherited component or a native scene component. To attach to a bone, first assign a skeletal mesh that provides the bone.

For example, given a Character Blueprint with a local scene component named `ToolMount` and a mesh with the `hand_r` bone, run the following in the editor with the Python Editor Script Plugin enabled.

```python
import unreal

player = unreal.load_asset("/Game/Characters/BP_Player")
bat = unreal.BATComponentLibrary
result = bat.set_attachment(player, "ToolMount", "Mesh", "hand_r")
if not result.success:
    raise RuntimeError(result.error)

if result.changed:
    unreal.BlueprintEditorLibrary.compile_blueprint(player)

actual = bat.get_attachment(player, "ToolMount")
if not actual.success:
    raise RuntimeError(actual.error)
print(actual.parent_name, actual.socket_name)
```

The result contains the resolved component name. For example, the native `Mesh` property on a Character can resolve to `CharacterMesh0`. An empty socket name means the component attaches at the parent origin. Omit the fourth argument to clear an existing socket.

The setter preserves the component's relative transform. It participates in editor Undo, rejects edits during PIE and leaves saving to the caller. Repeating an identical attachment returns `success=True` and `changed=False`. Check compiler diagnostics and the attachment before saving the Blueprint.
