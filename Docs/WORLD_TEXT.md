# World Text — worlds as files an agent can edit

`Content/Worlds/<name>.uworld.json` is a world as text: readable, greppable, diffable, and editable
with nothing but a text editor. It is the counterpart to the binary path in `UUWWorldSerializer`
(UWLD v2, compressed), which exists to send a world down a wire, not to be read.

| | Binary (`UUWWorldSerializer`) | Text (`UWWorldText`) |
|---|---|---|
| Purpose | shipping, streaming, saves | authoring, review, agents |
| Readable | no | yes |
| `git diff` | one opaque blob | line by line |
| `grep` | no | yes |
| Stable bytes | n/a | guaranteed |

Code: `Source/UWCreator/Public/Creator/UWWorldText.h`, `UWDocumentComposer.h`.
Tests: `UEWorlds.Creator.WorldText.*` and `UEWorlds.Creator.Compose.*` (10 tests).

---

## Why UE has no such thing out of the box

Asked plainly: *is there a Godot-script equivalent for levels in UE?* No, and the honest map of what
does exist is worth having before reaching for this:

| What | Text? | Nests? | Searchable without loading | Good for an agent |
|---|---|---|---|---|
| `.umap` / `.uasset` | no | — | via AssetRegistry tags | no |
| **T3D** (Ctrl+C on selection, Export Selected) | yes | no | no | for a clipboard-sized edit |
| **Level Instance / Packed Level Actor** | no (binary sub-level) | **yes** | no | placement only |
| **World Partition external actors** | no | no | no | one binary file per actor |
| **DataTable ↔ CSV/JSON** | yes | no | yes | for data, not for levels |
| **Verse** | yes | yes | yes | UEFN only, not this engine |
| **`.uworld.json` (this)** | yes | **yes** | yes | yes |

T3D is the only text format the editor itself round-trips, and it is per-selection, non-nesting and
undocumented in practice. Level Instances give real nesting but the nested thing is still a binary
`.umap`. So the nesting *idea* is Epic's; the text is ours.

---

## The format

Field names are what `FJsonObjectConverter` produces from `FUWWorldDocument`: first letter
lowercased, and `ID` becomes `Id` — so `ActorID` is `actorId`, `TemplateID` is `templateId`.

```json
{
	"actors": [
		{
			"actorId": "switch",
			"classPath": "/Script/UWObjects.UWSwitch",
			"location": { "x": 300, "y": 0, "z": 50 },
			"properties": {
				"SwitchType": { "type": "string", "stringValue": "Toggle" }
			}
		}
	],
	"connections": [
		{ "sourceActorId": "switch", "targetActorId": "door", "signalName": "Activated" }
	],
	"metadata": { "worldName": "Room", "formatVersion": 1 }
}
```

A property is always `{ "type": ..., "stringValue": ... }` — `bool`, `int`, `float`, `string`,
`vector`, `rotator`, `color`, `tag`, `class`, `object`, `array`. The value is text in every case;
`FUWPropertyValue::GetFloat()` and friends parse it back.

### Three rules make the text stable

The same document must produce the same bytes every time, or every save is a diff and review is
impossible. `UWWorldText::ToText` guarantees it:

1. **Keys are sorted.** `TMap` iterates in insertion order — stable within a run, meaningless
   between them.
2. **Empty fields are dropped.** A record has thirty-odd fields and a typical actor uses five.
   Anything dropped parses back to what the struct already defaults to. Numbers and booleans are
   never dropped: zero and false are values.
3. **LF, and a trailing newline.** UE's pretty writer emits CRLF on Windows, which would make the
   same document differ between machines.

Files are written UTF-8 **without a BOM** — the same trap `NALWorlds.uproject` sits in.

`FromText` deliberately does *not* resolve templates, which `UUWWorldSerializer::JsonToDocument`
does. A file that expanded its own templates on load would come back expanded on the next save, and
the author's document would be gone after one round trip.

---

## Nesting: a document inside a document

A record carrying `documentRef` is not an actor — it is a whole document standing at that record's
transform. This is the Level Instance idea in text.

```json
{
	"actors": [
		{ "actorId": "north", "documentRef": "room", "location": { "x": 0, "y": 0, "z": 0 } },
		{
			"actorId": "south",
			"documentRef": "room",
			"location": { "x": 0, "y": -2000, "z": 0 },
			"rotation": { "pitch": 0, "yaw": 90, "roll": 0 },
			"overrides": {
				"door.bLocked": { "type": "bool", "stringValue": "true" },
				"switch.SwitchType": { "type": "string", "stringValue": "OneShot" }
			}
		}
	]
}
```

`FUWDocumentComposer::Compose` replaces each such record with the contents of the document it names:

- **Every ID inside gains the instance's ID and a slash.** `north/door`, `south/switch`. That prefix
  is the whole point — it says where the thing came from, survives a `grep`, and means the same
  thing tomorrow, which an index or a GUID would not.
- **Roots are placed at the instance's transform**; anything with a `parentActorId` keeps its own,
  because it is already relative to its parent and must not be moved twice.
- **Connections and parent links are remapped** on both ends, so a room's wiring still works when
  there are two rooms.
- **`folderPath` follows the nesting**, so the outliner reads like the file does.
- **`overrides` are applied last**, keyed `InnerActorId.PropertyName` and split at the *last* dot —
  a property name never contains one, an ID from a deeper document might (`wing/door.bLocked`).
  `Location`, `Rotation` and `Scale` mean the actor's own transform; anything else lands in its
  properties.

Limits and failures:

- A **cycle** is refused and reported, never followed.
- **Depth is capped at 16** (`FUWDocumentComposer::MaxDepth`), the same as the template resolver.
- A **missing document, a nameless placement, or a too-deep chain is reported into `OutProblems`
  and everything else still composes.** A level with one broken reference should open with one thing
  missing, not refuse to open.

`Compose` returns false when anything went wrong, and `OutProblems` says what — in the same order
every time.

### Nesting vs. templates

Both exist and they are not the same thing:

- **`templateId`** — one actor inheriting from another (`FUWTemplateResolver`, CDDA-style, with
  `relativeModifiers` / `proportionalModifiers` / `extendTags` / `deleteTags`).
- **`documentRef`** — a whole scene placed inside a scene.

They compose in that order: nesting first, then templates inside the result.

---

## The example on disk

`Content/Worlds/room.uworld.json` and `house.uworld.json` are a working pair: a room (a door hung on
its frame, a switch wired to the door) and a house that places it twice, the second one locked by an
override. `UEWorlds.Creator.WorldText.TheExamplesInContentWorldsAreRealDocuments` loads and composes
those actual files and asserts on the result, so a documented example that has quietly stopped
parsing fails the build rather than misleading a reader.

They are hand-written, which is the point — that is the workflow this is for. Text written from code
(`UWWorldText::SaveToFile`) is additionally canonical in the sense above.

---

## Using it

```cpp
#include "Creator/UWWorldText.h"
#include "Creator/UWDocumentComposer.h"

FUWWorldDocument Doc;
UWWorldText::LoadFromFile(UWWorldText::PathFor(TEXT("house")), Doc);

TArray<FString> Problems;
FUWDocumentComposer::Compose(Doc, FUWDocumentComposer::FolderLoader(), Problems);
// Doc.Actors is now the flattened level; Problems says what could not be expanded.

UWWorldText::SaveToFile(Doc, UWWorldText::PathFor(TEXT("house_flat")));
```

Other entry points: `UWWorldText::FindDocuments()` (every `*.uworld.json` under `Content/Worlds`,
sorted), `UWWorldText::EnsureStableIDs()` (fills missing IDs as `<ClassName>_001` and reports
duplicates — derived from the class and a running number, never from a GUID, because an ID that
changes between runs turns every save into a rewrite of the whole file),
`FUWDocumentComposer::DirectReferences()` (what a document places, without following it).

## Schema Versioning (`SchemaVersion = 2`), Logical Aliases & Style Bible (UE 5.9)

- **`metadata.schemaVersion`** (current: `2`, `UWWorldFormat::CURRENT_SCHEMA_VERSION`): older documents (`0`/`1`) are automatically upgraded in-place by `UUWWorldSerializer::MigrateDocument()` during `JsonToDocument()`, including legacy `/Script/UEWorldsGameplay.*` → `/Script/UWObjects.*` class-path redirects.
- **Stable logical aliases (`uw:*`)**: authors and AI agents may write `"classPath": "uw:door"`, `"uw:switch"`, `"uw:campfire"`, etc. (23 built-in aliases) instead of brittle C++ module paths. `UUWWorldSerializer::ResolveClassPath()` resolves them transparently at spawn time, and `GetLogicalAliasForClassPath()` / `GetAllLogicalAliases()` provide reverse lookup and full discovery.
- **World Style Bible (`metadata.styleBible`)**: optional `FUWWorldStyleBible` block (`theme`, `lightingPreset`, `paletteKeywords`, `preferredMaterialTags`, `allowedAssetPacks`, `forbiddenTags`, `guidanceNotes`) injected automatically into LLM prompts by `UUWLuaContextProvider::CollectStyleBible()` to keep AI-authored worlds visually coherent.
- **Native UE 5.9 MCP Toolset (`UWCreatorToolset`)**: Editor builds automatically expose `ListWorldDocuments`, `ValidateWorldDocument`, `ResolvePrimitiveAlias`, `ListPrimitiveAliases`, `QueryTaxonomyTags`, `InspectEditorWorldSignals`, and `ExportEditorWorldToJson` over UE 5.9 `ModelContextProtocol` (`http://127.0.0.1:8000/mcp`).

## Not done yet

- **No commandlet builds a `.umap` from these files.** The documents compose into a
  `FUWWorldDocument`; spawning that into a saved level is the existing `UUWCreatorSubsystem` path and
  has not been wired to a headless `-run=` yet.
- **`Content/Worlds` is not cooked.** Loose `.json` under `Content` is ignored by the cooker; runtime/UGC
  worlds are loaded dynamically from text or `.uwld` buffers rather than cooked `.umap` packages.
