# Udon VM in RedUnityImporter

Updated: 2026-07-14.

This document describes the Udon VM architecture, VRChat program import, and the mapping between Unity/VRChat objects and Unreal Engine 5. It documents the current code rather than claiming full compatibility with the original VRChat VM.

Russian version: [UdonVMArchitecture.ru.md](UdonVMArchitecture.ru.md).

## Purpose

The plugin ports Unity world content to UE5 and runs imported Udon programs without the Unity runtime. The implementation is split into two modules:

- `RedUnityImporter` — editor-only import of YAML, `MonoBehaviour`, `SerializedUdonProgramAsset`, Unity object references, assets, and worlds.
- `RedUnityGame` — runtime module containing `URedUdonProgram`, `URedUdonBehaviourComponent`, the VM, the EXTERN library, and the media bridge. It does not depend on the editor module.

Main pipeline:

```text
Unity YAML / SerializedUdonProgramAsset
    -> URedUnitySerializedUdonProgramAsset
    -> serializedProgramCompressedBytes decompression
    -> Odin IUdonProgram decoding
    -> URedUdonProgram
    -> URedUdonBehaviourComponent
    -> FRedUdonVM
    -> UE5 objects and systems through EXTERN
```

## Main classes

| Class | Responsibility |
|---|---|
| `URedUnitySerializedUdonProgramAsset` | Imports a Unity `SerializedUdonProgramAsset` and creates the runtime asset. |
| `URedUnityUdonBehaviour` | Reads a Unity `UdonBehaviour`, its public variables, and Unity object references. |
| `URedUdonProgram` | Stores bytecode, instructions, initial heap, symbols, exported events, and EXTERN names. |
| `URedUdonBehaviourComponent` | Runtime behaviour instance on a UE actor; owns lifecycle, events, delayed events, and the VM. |
| `FRedUdonVM` | Executes instructions and owns the IP, stack, and runtime heap. |
| `FRedUdonExternRegistry` | Maps an EXTERN signature string to a `UFUNCTION`. |
| `URedUdonExternLibrary` | Implements Unity, .NET, and VRChat operations using UE5 APIs. |
| `URedUdonVideoPlayer` | Adapts `BaseVRCVideoPlayer` to UE Media Framework. |
| `URedUdonUrl` | Runtime equivalent of `VRCUrl`. |
| `URedUdonPlayerApi` | Local UE adaptation of part of `VRCPlayerApi`. |

## Program import

1. The importer resolves `serializedProgramAsset` from the Unity `UdonBehaviour`.
2. It decompresses `serializedProgramCompressedBytes` and decodes the Odin `IUdonProgram` payload.
3. Bytecode, initial heap, symbols, exported events, and the EXTERN table are stored in `URedUdonProgram`.
4. `serializedPublicVariablesBytesString` is decoded into `TMap<FName, FRedUdonValue>`.
5. Temporary `URedUnityObject` references are replaced with imported `AActor`, `USceneComponent`, and `URedUdonBehaviourComponent` instances.
6. A `URedUdonBehaviourComponent` is created on the actor; Unity `m_Enabled` is copied to auto-activation and active state.
7. At `BeginPlay`, the VM builds its runtime heap from the initial heap and public-variable overrides.

A standalone program asset does not contain the object table of a specific `MonoBehaviour`. Cross-object references are therefore finalized while importing the scene and resolving public variables.

### Fireworks program asset names and GUIDs

The reconstructed Fireworks programs now live under `Fireworks_2/UdonPrograms` with descriptive names such as `VideoManager.asset`, `LocalVideoPlayerAVPro.asset`, `URLSource.asset`, and `AVPro1080LL_VideoSource.asset`. The former hash-based files under `MonoBehaviour` remain provenance identifiers for generated disassembly and older diagnostics.

Renaming or moving a Unity asset does not change its identity while its `.meta` file is preserved. `UdonPrograms/guid-mapping.json` is the authoritative old-to-current mapping. The current 49 program `.meta` GUIDs match that file, and scene/prefab `serializedProgramAsset` references use only those current GUIDs.

## VM execution

Supported opcodes:

| Udon opcode | Behaviour |
|---|---|
| `NOP` | Performs no operation. |
| `PUSH` | Pushes a heap-variable address onto the stack, not the variable value itself. |
| `POP` | Removes the top address from the stack. |
| `COPY` | Copies a value between heap addresses; arrays retain reference semantics. |
| `JUMP` | Sets the IP to an immediate address. |
| `JUMP_IF_FALSE` | Jumps when the referenced heap value is false. |
| `JUMP_INDIRECT` | Reads the target address from the heap; also used for generated-method returns. |
| `EXTERN` | Resolves an operation name from the heap and invokes an intrinsic or registered UE function. |
| `ANNOTATION` | Bytecode metadata that does not modify program state. |

`FRedUdonVM` stores:

- the instruction pointer (`IP`);
- a stack of `uint32` heap addresses;
- a runtime heap of `FRedUdonValue` values;
- breakpoint/continue state;
- the last status or error message.

`MaxInstructionsPerEvent` prevents invalid bytecode from locking the game thread.

### Heap and value types

The VM supports `Boolean`, signed and unsigned integers, `Float`, `Double`, `String`, `Vector3`, `Quaternion`, `Color`, `Matrix4x4`, `Object`, and arrays of those types. `System.Object[]` may contain both `UObject` references and boxed primitive or array values.

Udon arrays are reference types. During `COPY`, the VM uses `URedUdonBoxedValue` so mutations remain visible from every heap slot referencing the same array instance.

Internal owner references are bound before every event:

| Udon heap reference | UE5 value |
|---|---|
| self `GameObject` | owner `AActor` |
| self `Transform` | owner actor's root `USceneComponent` |
| self `UdonBehaviour` | current `URedUdonBehaviourComponent` |

Both Odin heap-reference metadata and legacy symbols such as `__this_VRCUdonUdonBehaviour_*` are supported.

## Events and lifecycle

| Unity / Udon | Current UE5 implementation |
|---|---|
| `OnEnable` / `_onEnable` | `URedUdonBehaviourComponent::Activate` and initial startup. |
| `Start` / `_start` | Runs once after VM initialization. |
| `Update` / `_update` | Component tick. |
| `LateUpdate` / `_lateUpdate` | Runs after `_update` in the same component tick. |
| `FixedUpdate` / `_fixedUpdate` | Accumulator using `FixedUpdateInterval`. |
| `OnDisable` / `_onDisable` | `Deactivate` and `EndPlay`. |
| `Interact` / `_interact` | Explicit `Interact()` call. |
| player joined/left | `NotifyPlayerJoined` / `NotifyPlayerLeft`, including event heap variables. |
| trigger enter/exit | Actor begin/end overlap; passes an actor or local player wrapper. |
| custom event | Synchronous dispatch with a queue for nested events. |
| delayed frames/seconds | Component-owned queue; a one-frame delay cannot run in the tick in which it was scheduled. |

Unity player-loop parity is not complete. `_postLateUpdate`, separate `EventTiming::Update/LateUpdate` queues, collision callbacks, most input/pickup/station callbacks, and networking lifecycle still require work.

## Unity to UE5 mapping

Status meanings:

- **Imported** — the importer actually creates this object while importing a Unity world.
- **Runtime bridge** — the EXTERN library works with this type, but generic scene-component import may still be incomplete.
- **Partial** — only the currently required subset is implemented.
- **None** — no complete mapping exists yet.

| Unity / VRChat | UE5 / RedUnity | Status and notes |
|---|---|---|
| `GameObject` | `AActor` | **Imported.** One actor is created for a Unity object. |
| `Transform` | root `USceneComponent` | **Imported.** Hierarchy uses attachment; position is multiplied by 100 to convert metres to centimetres. |
| `Prefab` / `PrefabInstance` | actor hierarchy | **Imported.** Prefab modifications are applied before world creation. |
| `Mesh` | `UStaticMesh` | **Imported.** |
| `MeshFilter` + `MeshRenderer` | `UStaticMeshComponent` | **Imported, partial.** Geometry is supported; full material/rendering parity is not claimed. |
| `LODGroup` | LOD models in one `UStaticMesh` | **Imported.** Unity screen-relative heights are retained. |
| `MonoBehaviour` with `UdonBehaviour` | `URedUdonBehaviourComponent` | **Imported.** Program, enabled state, and public variables are transferred. |
| `SerializedUdonProgramAsset` | `URedUdonProgram` | **Imported.** The Odin program is decoded into a UE asset. |
| `UnityEngine.Object` | `UObject` | **Runtime bridge.** Unity null/validity is adapted to `IsValid`. |
| `Component` | `UActorComponent` | **Runtime bridge, partial.** Part of the GetComponent family is implemented. |
| `Transform` API | `USceneComponent` | **Runtime bridge.** Position, rotation, scale, hierarchy, and selected transform operations. |
| `VRCUrl` | `URedUdonUrl` | **Runtime bridge.** Stores the original URL string. |
| `BaseVRCVideoPlayer` / AVPro source | `URedUdonAVProVideoPlayerComponent` / `URedUdonVideoPlayer` | **Import and runtime bridge.** The SDK component resolves as the Udon heap object and owns the UE Media Framework proxy. |
| AVPro playback backend | UE Media Framework / Electra | **Works for the tested Fireworks URL.** Load, ready, play, pause, stop, seek, and loop have a bridge. |
| `AudioClip` / `AudioSource` | `USoundWave` / `URedUdonAudioComponent` | **Import and runtime bridge.** WAV/OGG assets import by GUID; play-on-awake, loop, volume, mute, pitch, priority, spatial attenuation, and curves are transferred. Every Fireworks AudioSource EXTERN is covered. `VRCAVProVideoSpeaker` creates one media output per attached AudioSource, preserves its volume/mute/attenuation, and implements StereoMix plus channel selection 1-8. |
| `ParticleSystem.isPlaying` | `UActorComponent::IsActive` | **Partial.** This is an approximation, not full Niagara/Cascade semantics. |
| `UI.Slider` | `USlider` | **Runtime bridge.** Value and maximum value. |
| `UI.Toggle` | `UCheckBox` | **Runtime bridge.** IsOn. |
| `UI.Text` | `UTextBlock` | **Runtime bridge.** Text assignment. |
| `VRCPlayerApi` | `URedUdonPlayerApi` | **Partial.** Local player/controller, position, rotation, id, and display name. `IsUserInVR` is currently a stub. |
| tracking data | `URedUdonTrackingData` | **Partial.** Position and rotation. |
| `DataToken`, `DataList`, `DataDictionary` | corresponding `URedUdonData*` classes | **Runtime bridge, partial.** Operations required by current programs are implemented. |
| `AsyncGPUReadbackRequest` | `URedUdonAsyncGPUReadbackRequest` | **Partial.** A render-target path exists. |
| shader global setters | — | **Stub.** The EXTERN resolves but changes no state. |
| `VRCGraphics.Blit` | — | **Stub.** The EXTERN resolves but performs no operation. |
| `Renderer`, `Material`, `MaterialPropertyBlock` | UE materials / dynamic material instances | **No complete bridge.** This blocks generic video output on an imported screen. |
| VRChat networking, ownership, sync | UE networking | **Partial/none.** Local approximations exist, but there is no complete transport or synced-variable protocol. |
| Collider/Rigidbody callbacks | UE collision/physics | **No generic mapping.** Only actor overlaps currently feed trigger events. |

### Coordinate-system differences

Unity position uses metres while UE uses centimetres, so imported `m_LocalPosition` is multiplied by `100`. The current `URedUnityTransform::GetTransform` passes quaternion and scale through directly. Any asset requiring handedness or axis conversion must be verified in the imported scene; this document does not claim a universal conversion for every Unity coordinate case.

## EXTERN dispatch

Udon stores an external operation as a string, for example:

```text
VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__Play__SystemVoid
```

The VM handles it in one of two ways:

1. **Intrinsic** — implemented directly inside `FRedUdonVM`, including arrays and selected numeric, string, and system operations.
2. **Registered** — `FRedUdonExternRegistry` resolves a `UFUNCTION` in `URedUdonExternLibrary`, reads arguments from stack-referenced heap slots, and invokes it through UE reflection.

Statuses in `FireworksUdonExterns.csv`:

- `Registered` — a non-empty runtime handler exists; full Unity parity is not guaranteed;
- `Partial` — explicitly marked useful but incomplete implementation;
- `Stub` — a no-op or fixed placeholder result;
- `Intrinsic` — recognized inside the VM;
- `Missing` — no handler exists and the event terminates with `Unknown EXTERN`.

Current Fireworks coverage is 586 unique signatures: 156 registered, 0 partial, 8 stub, 110 intrinsic, and 312 missing.

## Media bridge

`URedUdonVideoPlayer` lazily creates media resources and routes UE callbacks back into Udon:

```text
LoadURL
    -> IRedUdonMediaBackend::OpenUrl
    -> UMediaPlayer::OpenUrl
    -> OnMediaOpened
    -> _onVideoReady
    -> VideoTXL manager callbacks
    -> Play
    -> _onVideoStart
```

`IRedUdonMediaBackend` allows automation tests to use a fake backend without network or decoder access. The focused `EndToEnd` test validates the complete VideoTXL playback chain with the four current named program assets. The current full-scene export no longer serializes the legacy native `VRCAVProVideoPlayer` script, so `FullSceneImport` validates scene reconstruction, actor/component import, Udon references, and initialization, then skips native AVPro playback assertions when that proxy is absent. An earlier live PIE run additionally confirmed `IMediaPlayer::Open`, ready, playing, and advancing playback time with the legacy proxy present.

This does not yet prove that the video texture is connected to the correct imported screen material or that the audio route fully matches the Unity world.

## Debugging and tests

The `URedUdonProgram` editor displays disassembly, heap, stack, IP, exported events, and breakpoints. The PIE debugger can attach to a runtime component using the same program.

MCP tools can:

- discover Udon instances;
- inspect heap, stack, status, and media state;
- set breakpoints;
- step, continue, and stop execution;
- send custom events;
- start, stop, and pause PIE.

Main automation tests:

- `RedUnityGame.Udon.VM` — opcode, heap, array, owner-reference, and intrinsic tests;
- `RedUnityImporter.Udon.Fireworks.LocalVideoPlayer.EndToEnd` — four real programs with manually assembled runtime references;
- `RedUnityImporter.Udon.Fireworks.LocalVideoPlayer.FullSceneImport` — complete Fireworks import with a fake media backend.

## Known limitations

- Most Fireworks EXTERN signatures are still missing.
- The intrinsic matcher for some system classes is broader than the semantics covered by tests.
- The renderer/material/shader bridge is incomplete.
- Shader global setters and graphics blit remain stubs.
- Networking, ownership, and variable synchronization are not equivalent to VRChat.
- Event timing does not fully match the Unity player loop.
- The Odin heap materializer restores primitive, vector, matrix, object, and mixed boxed arrays; common Unity value structs have native representations, while other named value structs retain their recursively boxed fields instead of collapsing to placeholders.
- UI, audio, physics, and rendering mappings require validation at both function and imported-scene level.

See [UdonVMRoadmap.md](UdonVMRoadmap.md) for planned work and [FireworksUdonExterns.md](FireworksUdonExterns.md) for the complete Fireworks EXTERN report.
