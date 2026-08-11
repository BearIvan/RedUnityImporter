# Udon VM в RedUnityImporter

Актуально на 2026-07-14.

Этот документ описывает архитектуру Udon VM, импорт программ VRChat и соответствие объектов Unity/VRChat объектам Unreal Engine 5. Документ отражает текущее состояние кода, а не полную совместимость с оригинальной VM VRChat.

English version: [UdonVMArchitecture.en.md](UdonVMArchitecture.en.md).

## Назначение

Плагин переносит Unity world content в UE5 и выполняет импортированные Udon-программы без Unity runtime. Решение разделено на два модуля:

- `RedUnityImporter` — editor-only импорт YAML, `MonoBehaviour`, `SerializedUdonProgramAsset`, Unity object references, ассетов и мира.
- `RedUnityGame` — runtime-модуль с `URedUdonProgram`, `URedUdonBehaviourComponent`, VM, EXTERN-библиотекой и media bridge. Он не зависит от editor-модуля.

Основной сценарий:

```text
Unity YAML / SerializedUdonProgramAsset
    -> URedUnitySerializedUdonProgramAsset
    -> распаковка serializedProgramCompressedBytes
    -> декодирование Odin IUdonProgram
    -> URedUdonProgram
    -> URedUdonBehaviourComponent
    -> FRedUdonVM
    -> UE5 objects и systems через EXTERN
```

## Основные классы

| Класс | Роль |
|---|---|
| `URedUnitySerializedUdonProgramAsset` | Импортирует Unity `SerializedUdonProgramAsset` и создаёт runtime asset. |
| `URedUnityUdonBehaviour` | Читает Unity `UdonBehaviour`, public variables и ссылки на Unity objects. |
| `URedUdonProgram` | Хранит bytecode, инструкции, initial heap, symbols, exported events и EXTERN names. |
| `URedUdonBehaviourComponent` | Runtime-экземпляр поведения на UE actor; управляет lifecycle, событиями, delayed events и VM. |
| `FRedUdonVM` | Выполняет инструкции, хранит IP, stack и runtime heap. |
| `FRedUdonExternRegistry` | Сопоставляет строковую EXTERN-сигнатуру с `UFUNCTION`. |
| `URedUdonExternLibrary` | Реализации Unity, .NET и VRChat операций на UE5 API. |
| `URedUdonVideoPlayer` | Адаптер `BaseVRCVideoPlayer` к UE Media Framework. |
| `URedUdonUrl` | Runtime-аналог `VRCUrl`. |
| `URedUdonPlayerApi` | Локальная UE-адаптация части `VRCPlayerApi`. |

## Импорт программы

1. Импортер находит `serializedProgramAsset` в Unity `UdonBehaviour`.
2. `serializedProgramCompressedBytes` распаковывается, после чего декодируется Odin payload `IUdonProgram`.
3. В `URedUdonProgram` записываются bytecode, initial heap, symbols, exported events и EXTERN table.
4. `serializedPublicVariablesBytesString` декодируется в `TMap<FName, FRedUdonValue>`.
5. Временные ссылки на `URedUnityObject` заменяются импортированными `AActor`, `USceneComponent` и `URedUdonBehaviourComponent`.
6. На actor создаётся `URedUdonBehaviourComponent`; Unity `m_Enabled` переносится в `bAutoActivate` и active state.
7. В `BeginPlay` VM создаёт runtime heap из initial heap и public-variable overrides.

Standalone program asset не содержит object table конкретного `MonoBehaviour`. Поэтому межобъектные ссылки окончательно восстанавливаются при импорте сцены и разрешении public variables.

### Имена и GUID программ Fireworks

Реконструированные программы Fireworks теперь находятся в `Fireworks_2/UdonPrograms` под понятными именами, например `VideoManager.asset`, `LocalVideoPlayerAVPro.asset`, `URLSource.asset` и `AVPro1080LL_VideoSource.asset`. Старые hash-имена из `MonoBehaviour` остаются provenance-идентификаторами для сгенерированных disassembly и старых диагностик.

Переименование или перенос Unity asset не меняет его идентификатор, пока сохраняется `.meta`. Авторитетное соответствие старых и текущих GUID хранится в `UdonPrograms/guid-mapping.json`. Сейчас GUID всех 49 program `.meta` совпадают с mapping-файлом, а `serializedProgramAsset` в сценах и prefab использует только текущие GUID.

## Выполнение VM

Поддерживаемые opcodes:

| Udon opcode | Поведение |
|---|---|
| `NOP` | Ничего не делает. |
| `PUSH` | Кладёт адрес heap-переменной в stack. Это не само значение переменной. |
| `POP` | Удаляет верхний адрес из stack. |
| `COPY` | Копирует значение между heap-адресами; массивы сохраняют ссылочную семантику. |
| `JUMP` | Устанавливает IP в непосредственный адрес. |
| `JUMP_IF_FALSE` | Переходит по адресу, если значение из heap ложно. |
| `JUMP_INDIRECT` | Берёт адрес перехода из heap; используется в том числе для возврата из generated methods. |
| `EXTERN` | Разрешает имя операции из heap и вызывает intrinsic либо зарегистрированную UE-функцию. |
| `ANNOTATION` | Метаданные bytecode; не меняют состояние программы. |

`FRedUdonVM` хранит:

- instruction pointer (`IP`);
- stack из `uint32` heap-адресов;
- runtime heap из `FRedUdonValue`;
- состояние breakpoint/continue;
- текст последней ошибки или состояния.

На одно событие действует `MaxInstructionsPerEvent`, чтобы ошибочный bytecode не зациклил game thread.

### Heap и типы

Поддерживаются `Boolean`, signed/unsigned integer, `Float`, `Double`, `String`, `Vector3`, `Quaternion`, `Color`, `Matrix4x4`, `Object` и массивы этих типов. `System.Object[]` может содержать `UObject` и boxed primitive/array values.

Массивы Udon являются ссылочными типами. При `COPY` VM использует `URedUdonBoxedValue`, чтобы изменения массива были видны из всех heap slots, которые ссылаются на тот же экземпляр.

Внутренние owner references заполняются перед выполнением каждого события:

| Udon heap reference | UE5 value |
|---|---|
| self `GameObject` | owner `AActor` |
| self `Transform` | root `USceneComponent` owner actor |
| self `UdonBehaviour` | текущий `URedUdonBehaviourComponent` |

Поддерживаются как Odin metadata для heap references, так и legacy symbols вида `__this_VRCUdonUdonBehaviour_*`.

## События и lifecycle

| Unity / Udon | Текущая реализация UE5 |
|---|---|
| `OnEnable` / `_onEnable` | `URedUdonBehaviourComponent::Activate` и первоначальный запуск. |
| `Start` / `_start` | Один раз после инициализации VM. |
| `Update` / `_update` | Component tick. |
| `LateUpdate` / `_lateUpdate` | Выполняется после `_update` в том же component tick. |
| `FixedUpdate` / `_fixedUpdate` | Аккумулятор с интервалом `FixedUpdateInterval`. |
| `OnDisable` / `_onDisable` | `Deactivate` и `EndPlay`. |
| `Interact` / `_interact` | Явный вызов `Interact()`. |
| player joined/left | `NotifyPlayerJoined` / `NotifyPlayerLeft` с заполнением event heap variable. |
| trigger enter/exit | Actor begin/end overlap; передаётся actor либо локальный player wrapper. |
| custom event | Синхронный вызов с очередью для вложенных событий. |
| delayed frames/seconds | Очередь компонента; событие с задержкой в один кадр не исполняется в том же tick, где поставлено. |

Пока нет полного соответствия фазам Unity: `_postLateUpdate`, отдельные очереди `EventTiming::Update/LateUpdate`, collision callbacks, большинство input/pickup/station callbacks и networking lifecycle ещё требуют реализации.

## Сопоставление Unity и UE5

Статусы:

- **Импорт** — объект действительно создаётся при импорте Unity world.
- **Runtime bridge** — тип используется EXTERN-библиотекой, но общий импорт такого компонента может быть неполным.
- **Частично** — реализована только необходимая часть поведения.
- **Нет** — полноценного соответствия пока нет.

| Unity / VRChat | UE5 / RedUnity | Статус и замечания |
|---|---|---|
| `GameObject` | `AActor` | **Импорт.** Один Unity object создаёт actor. |
| `Transform` | root `USceneComponent` | **Импорт.** Иерархия переносится через attachment; position умножается на 100 для перехода из метров в сантиметры. |
| `Prefab` / `PrefabInstance` | actor hierarchy | **Импорт.** Prefab modifications применяются импортёром до создания мира. |
| `Mesh` | `UStaticMesh` | **Импорт.** |
| `MeshFilter` + `MeshRenderer` | `UStaticMeshComponent` | **Импорт, частично.** Геометрия поддерживается; полная material/render parity не заявлена. |
| `LODGroup` | LOD models одного `UStaticMesh` | **Импорт.** Используются Unity screen-relative heights. |
| `MonoBehaviour` с `UdonBehaviour` | `URedUdonBehaviourComponent` | **Импорт.** Program, enabled state и public variables переносятся. |
| `SerializedUdonProgramAsset` | `URedUdonProgram` | **Импорт.** Odin program декодируется в UE asset. |
| `UnityEngine.Object` | `UObject` | **Runtime bridge.** Unity null/validity адаптируется к `IsValid`. |
| `Component` | `UActorComponent` | **Runtime bridge, частично.** Реализована часть GetComponent-family. |
| `Transform` API | `USceneComponent` | **Runtime bridge.** Position, rotation, scale, hierarchy и часть transform operations. |
| `VRCUrl` | `URedUdonUrl` | **Runtime bridge.** Хранит исходную URL-строку. |
| `BaseVRCVideoPlayer` / AVPro source | `URedUdonAVProVideoPlayerComponent` / `URedUdonVideoPlayer` | **Импорт и runtime bridge.** SDK-компонент разрешается как объект в Udon heap и владеет прокси UE Media Framework. |
| AVPro playback backend | UE Media Framework / Electra | **Работает для проверенного Fireworks URL.** Load, ready, play, pause, stop, seek и loop имеют bridge. |
| `AudioClip` / `AudioSource` | `USoundWave` / `URedUdonAudioComponent` | **Импорт и runtime bridge.** WAV/OGG импортируются по GUID; переносятся play-on-awake, loop, volume, mute, pitch, priority, spatial attenuation и curves. Все используемые Fireworks EXTERN поддержаны. `VRCAVProVideoSpeaker` создаёт отдельный media-output для каждого AudioSource, сохраняет его volume/mute/attenuation и поддерживает StereoMix вместе с выбором каналов 1-8. |
| `ParticleSystem.isPlaying` | `UActorComponent::IsActive` | **Частично.** Это приближение, не полная Niagara/Cascade семантика. |
| `UI.Slider` | `USlider` | **Runtime bridge.** Value и max value. |
| `UI.Toggle` | `UCheckBox` | **Runtime bridge.** IsOn. |
| `UI.Text` | `UTextBlock` | **Runtime bridge.** Установка текста. |
| `VRCPlayerApi` | `URedUdonPlayerApi` | **Частично.** Локальный player/controller, position, rotation, id и display name. `IsUserInVR` пока stub. |
| tracking data | `URedUdonTrackingData` | **Частично.** Position и rotation. |
| `DataToken`, `DataList`, `DataDictionary` | `URedUdonDataToken`, `URedUdonDataList`, `URedUdonDataDictionary` | **Runtime bridge, частично.** Реализованы используемые операции. |
| `AsyncGPUReadbackRequest` | `URedUdonAsyncGPUReadbackRequest` | **Частично.** Поддерживается путь через render target. |
| Shader global setters | — | **Stub.** EXTERN разрешается, но пока ничего не изменяет. |
| `VRCGraphics.Blit` | — | **Stub.** EXTERN разрешается, но операция не выполняется. |
| `Renderer`, `Material`, `MaterialPropertyBlock` | UE materials / dynamic material instances | **Нет полноценного bridge.** Это блокирует универсальный вывод видео на импортированный экран. |
| VRChat networking, ownership, sync | UE networking | **Частично/нет.** Есть локальные приближения, но нет полноценного transport и synced-variable protocol. |
| Collider/Rigidbody callbacks | UE collision/physics | **Нет общего соответствия.** Используются только actor overlaps для trigger events. |

### Различия систем координат

Unity хранит position в метрах, UE — в сантиметрах, поэтому импортированный `m_LocalPosition` умножается на `100`. Текущий `URedUnityTransform::GetTransform` передаёт quaternion и scale напрямую. Если для конкретного asset требуется смена handedness или осей, это должно проверяться на импортированной сцене; документ не заявляет универсальную конверсию всех Unity coordinate cases.

## EXTERN

Udon хранит внешнюю операцию как строку, например:

```text
VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__Play__SystemVoid
```

VM обрабатывает её двумя способами:

1. **Intrinsic** — операция реализована непосредственно в `FRedUdonVM` (массивы, часть чисел, строк и системных типов).
2. **Registered** — `FRedUdonExternRegistry` находит `UFUNCTION` в `URedUdonExternLibrary`, извлекает аргументы по heap-адресам из stack и вызывает функцию через UE reflection.

Статусы отчёта `FireworksUdonExterns.csv`:

- `Registered` — найден непустой runtime handler; полная Unity parity не гарантируется;
- `Partial` — явно отмеченная полезная, но неполная реализация;
- `Stub` — no-op либо фиксированный placeholder result;
- `Intrinsic` — распознано внутренней VM;
- `Missing` — обработчика нет, VM завершит событие с `Unknown EXTERN`.

Текущее покрытие Fireworks: 586 уникальных сигнатур — 156 registered, 0 partial, 8 stub, 110 intrinsic и 312 missing.

## Media bridge

`URedUdonVideoPlayer` создаёт media resources лениво и перенаправляет callbacks UE обратно в Udon:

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

`IRedUdonMediaBackend` позволяет automation tests использовать fake backend, не открывая сеть и decoder. Целевой тест `EndToEnd` проверяет полную VideoTXL playback-цепочку на четырёх текущих именованных program assets. Текущий экспорт полной сцены больше не сериализует legacy-скрипт нативного `VRCAVProVideoPlayer`, поэтому `FullSceneImport` проверяет восстановление сцены, импорт actor/component, Udon references и инициализацию, а native AVPro playback assertions пропускает при отсутствии proxy. Более ранняя живая PIE-проверка с legacy proxy дополнительно подтвердила `IMediaPlayer::Open`, ready, playing и изменение playback time.

Это ещё не доказывает, что video texture подключена к правильному материалу импортированного экрана или что audio route полностью совпадает с Unity world.

## Отладка и тесты

Редактор `URedUdonProgram` показывает disassembly, heap, stack, IP, exported events и breakpoints. PIE debugger может подключаться к runtime component той же программы.

MCP tools позволяют:

- искать Udon instances;
- читать heap, stack, status и media state;
- ставить breakpoints;
- выполнять step, continue и stop;
- отправлять custom events;
- запускать, останавливать и ставить PIE на паузу.

Основные automation tests:

- `RedUnityGame.Udon.VM` — opcode, heap, arrays, owner references и intrinsics;
- `RedUnityImporter.Udon.Fireworks.LocalVideoPlayer.EndToEnd` — четыре настоящие программы с вручную собранными runtime references;
- `RedUnityImporter.Udon.Fireworks.LocalVideoPlayer.FullSceneImport` — полный импорт Fireworks и fake media backend.

## Известные ограничения

- Большая часть Fireworks EXTERN пока missing.
- Intrinsic matcher для некоторых системных классов шире, чем реально проверенная семантика.
- Renderer/material/shader bridge не завершён.
- Shader global setters и graphics blit остаются stubs.
- Networking, ownership и variable synchronization не эквивалентны VRChat.
- Event timing не полностью повторяет Unity player loop.
- Odin heap materializer восстанавливает primitive, vector, matrix, object и mixed boxed массивы; распространённые Unity value structs имеют нативное представление, а остальные именованные структуры сохраняют рекурсивно упакованные поля вместо placeholder-значений.
- UI, audio, physics и rendering mappings требуют проверки не только на уровне функции, но и на уровне импортированного компонента и сцены.

План дальнейшей работы находится в [UdonVMRoadmap.md](UdonVMRoadmap.md), а полный список Fireworks EXTERN — в [FireworksUdonExterns.md](FireworksUdonExterns.md).
