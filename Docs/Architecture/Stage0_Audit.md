# Этап 0. Аудит проекта

Дата: 2026-12-22. Отправная точка — тег `baseline-working` (коммит `5a0a0db`). Это тот же проект, что в архиве Obolon_UE55_v07.zip. Работа этапа ведётся в ветке `stage0-architecture`.

Все пути ниже даны от корня проекта. Функции и числа взяты из кода; если что-то не проверялось, это сказано прямо.

## 1. Коротко

- Unreal Engine 5.5.4. Один модуль C++ `Obolon`, 22 файла и 4797 строк в [Source/Obolon](../../Source/Obolon) на момент `baseline-working`.
- Плагины ([Obolon.uproject](../../Obolon.uproject)): ProceduralMeshComponent, EnhancedInput, PCG, Water. Только для редактора: PythonScriptPlugin и EditorScriptingUtilities.
- Город не хранится в .umap. Его геометрию заранее собирают скрипты Python 3.12 в бинарные файлы [Content/Obolon](../../Content/Obolon). Во время игры C++ читает эти файлы напрямую.
- Две игровые карты устроены по-разному:
  - город `Obolon_Test` — своя подгрузка ячеек;
  - район `Obolon_District` — World Partition.

  Сравнение в разделе 6.

## 2. Классы C++

| Класс | Файл | Что делает |
|---|---|---|
| `AObolonCity` | [Obolon.h](../../Source/Obolon/Obolon.h), [Obolon.cpp](../../Source/Obolon/Obolon.cpp) | Один на карту, `NotPlaceable`, его создаёт `AObolonMode::InitGame`. Отвечает за многое: (1) `Load()` читает `Runtime/Ground.bin`, `Boundary.txt`, `Places.txt`, `Stops.txt`, `Panels.txt`; (2) подгружает ячейки (`RefreshCells`); (3) держит игрока на земле и внутри границы (`Hold`, `Guard`, `InsideArea`); (4) задаёт солнце, туман и дождь (`UpdateSun`, `HandleKeys`); (5) ведёт маршрут по точкам `Stops`; (6) телепортирует к местам 1–9 и домам P01–P07; (7) раскладывает дробовики и мишени (`Supply`). |
| `AObolonCell` | Obolon.h/.cpp | Одна ячейка 168 × 168 м. `Populate()` читает `Cells/cXX_YY.bin` (формат OBL1, см. [Pipeline.md](../Pipeline.md)) и строит ProceduralMesh (`bUseAsyncCooking`), инстансы HISM и сплайны. `SetRain` делает асфальт мокрым. |
| `AObolonPawn` | Obolon.h/.cpp | Машина. Едет по сетке высот без физики, реализует `IObolonUsable` (E — сесть или выйти). |
| `AObolonMode` | Obolon.h/.cpp | Режим игры города. Персонаж — `AObolonCharacter`, HUD — `AObolonHUD`. Создаёт город, а с ключом `-ObolonProbe` — автопроверку. Игрок появляется в фиксированной точке (483.5, 55175.5, 810) см. |
| `AObolonCharacter` | [ObolonCharacter.h](../../Source/Obolon/ObolonCharacter.h) | Персонаж от первого лица: ходьба, бег, присед, прыжок, кнопка E. |
| `AObolonHUD` | ObolonCharacter.h | Полоски, патроны, прицел, миникарта и карта на M. Карту рисует `FObolonMap` ([ObolonMap.h](../../Source/Obolon/ObolonMap.h), обычная структура, не UObject). |
| `AObolonMoveMode` | ObolonCharacter.h | Режим тестовой карты движения и района. Машины в нём нет. |
| `UObolonStats` | [ObolonStats.h](../../Source/Obolon/ObolonStats.h) | Компонент здоровья и выносливости. Подходит любому актору, урон получает через `ApplyDamage`. |
| `UObolonArsenal` | [ObolonWeapon.h](../../Source/Obolon/ObolonWeapon.h) | Компонент оружия: слоты, огонь, перезарядка, разброс. Подходит любому Pawn. |
| `UObolonWeapon` | ObolonWeapon.h | Data Asset оружия (`/Game/Weapons/DA_*`). |
| `AObolonPickup` | ObolonWeapon.h | Оружие на земле. Подбирается касанием, может появляться снова. |
| `IObolonUsable` | [ObolonDummy.h](../../Source/Obolon/ObolonDummy.h) | Интерфейс кнопки «действие» (E). |
| `AObolonDummy` | ObolonDummy.h | Мишень с `UObolonStats`. |
| `AObolonFx` | [ObolonFx.h](../../Source/Obolon/ObolonFx.h) | Трассеры, искры, следы и звук на всю карту. Создаётся при первом обращении. |
| `UObolonNavigation`, `UObolonDistrictTools` | [ObolonDistrict.h](../../Source/Obolon/ObolonDistrict.h) | Навигация района и функции для `Tools/UE_District.py`: streaming WP, высоты ландшафта, сборка NavMesh. |
| `AObolonProbe` | [ObolonProbe.h](../../Source/Obolon/ObolonProbe.h) | Автопроверки движения, города и района. Описание — [Checks.md](../Checks.md). |

**Погода и свет.** Отдельного класса нет: всё лежит в `AObolonCity`.
- Компоненты: `SkyAtmosphere`, `DirectionalLight` (Sun), `ExponentialHeightFog` (Haze), `SkyLight` и пост-процесс «тушь» `M_ObolonInk`.
- Время суток — поле `Hours` и функция `UpdateSun()`, которая заодно включает фары машины.
- Клавиши: T и Y — время, G — дождь (`AObolonCell::SetRain` на всех ячейках), B — тушь.

## 3. Content

| Папка | Файлов | Что внутри | Кто создаёт |
|---|---|---|---|
| Content/Obolon/Cells | 243 .bin, 27 МБ | Геометрия города по ячейкам | `Tools/build.py` |
| Content/Obolon/Runtime | 5 (Ground.bin 31 МБ и 4 .txt) | Сетка высот и признаков, граница, места, точки маршрута, дома | `Tools/height.py`, `route.py`, `authoring.py` |
| Content/CityMaterials | 38 .uasset | Материалы M_* и текстуры T_* города | `Tools/UE_Materials.py`, `UE_Ink.py` (из SourceArt) |
| Content/Maps | 3 .umap и 1 .uasset | Obolon_Test, Obolon_Move, Obolon_District и его HLOD | `init_unreal.py`, `UE_MoveMap.py`, `UE_District.py` |
| Content/District | District.json, 78 материалов, 4 меша | Данные и ассеты района | `Tools/UE_District.py` |
| Content/\_\_ExternalActors\_\_, \_\_ExternalObjects\_\_ | 1002 и 52 | Акторы World Partition района | редактор (One File Per Actor) |
| Content/Weapons | 5 Data Asset и 10 звуков | Оружие | `Tools/UE_Weapons.py`, звуки — `weapon_sounds.py` |
| Content/Python | init_unreal.py | Настройка при первом открытии редактора | вручную |
| Content/Collections, Developers | пусто | Служебные папки редактора | редактор |

Пакеты `Obolon/Cells` и `Obolon/Runtime` при упаковке кладутся как обычные файлы (`DirectoriesToAlwaysStageAsUFS` в [DefaultGame.ini](../../Config/DefaultGame.ini)). `CityMaterials` готовятся всегда (`DirectoriesToAlwaysCook`): код загружает их по пути.

## 4. Система генерации

Порядок сборки ([Pipeline.md](../Pipeline.md), `Tools/rebuild.py`): prepare → height → build → route → authoring → glb → atlas → verify.

- Исходные данные лежат в `Geo/`: выборка OSM, восстановленная река, высоты и граница.
- Масштаб 1 : 2 по горизонтали.
- Рабочие оси: X на восток, Y на юг, единица — метр. В UE это сантиметры: метры × 100.
- Сетка высот `Ground.bin`: 4032² значений с шагом 0,75 м от угла (−1312, −1412) м. Признаки: 0x1000 — дорога, 0x2000 — здание, 0x4000 — вода, 0x8000 — вне зоны.
- Ячейки: 18 × 18 по 168 м от того же угла, 243 файла. Реестр ячеек — `Geo/Cells.json`.
- Имена мест 1–9 и точек маршрута пишет `Tools/route.py` в `Geo/TestDrive.json`. В `Places.txt` и `Stops.txt` попадают только координаты.

Район строит отдельно `Tools/UE_District.py` по плану `Tools/district_layout.py` в редакторе UE. Запуск — `Tools/BuildDistrict.ps1`.

## 5. Загрузка и выгрузка ячеек (город)

> Описание на момент этапа 0. Радиусы и файлы прежние, но теперь ячейки читаются в фоне и строятся по частям: [CellStreaming.md](CellStreaming.md).

1. `AObolonMode::InitGame` создаёт `AObolonCity`. `Load()` читает файлы Runtime.
2. `AObolonCity::Tick` раз в 0,29 с вызывает `RefreshCells(позиция игрока)`. После телепорта — сразу (`StreamTimer = 0`).
3. `RefreshCells` проходит все 18 × 18 ячеек. Ключ в `TMap Streaming` — `18 * X + Y`. Расстояние считается от игрока до центра ячейки (`OriginOf`):
   - меньше 630 м и файл есть: `SpawnActorDeferred<AObolonCell>`, затем `TileX/TileY`, `FinishSpawning`, `SetRain`;
   - больше 775 м: `Destroy()`.

   Зазор 145 м не даёт ячейке мигать на краю.
4. `AObolonCell::BeginPlay` вызывает `Populate()`. Файл читается целиком в игровом потоке. Коллизия ProceduralMesh готовится асинхронно, поэтому `AObolonCity::Hold` держит игрока над землёй, пока луч не упрётся в коллизию.
5. В мире с World Partition `RefreshCells` сразу выходит: ячейки там расставляет редактор (`Tools/UE_Partition.py`, карта `Obolon_WP`). Такой карты в проекте сейчас нет.

**Объекты игрового слоя до этапа 0.** Дробовики и мишени создаёт `AObolonCity::Supply` один раз в `BeginPlay`. К ячейкам они не привязаны и живут до конца игры.

## 6. Город и район

| | Город `Obolon_Test` (основная карта) | Район `Obolon_District` |
|---|---|---|
| География | Реальная Оболонь по OSM, масштаб 1 : 2 | Придуманный блок-аут 450 × 450 м по плану `district_layout.py` |
| Размер | Сетка 3024 × 3024 м, граница из 104 точек | Невидимая стена на ±285 м |
| Где геометрия | Файлы .bin, читаются во время игры; в .umap почти ничего нет | Акторы уровня, 1002 внешних файла |
| Подгрузка | Своя: `AObolonCity::RefreshCells` | World Partition, HLOD0 |
| Режим игры | `AObolonMode`: персонаж и машина | `AObolonMoveMode`: персонаж, без машины |
| Оси | X — восток, Y — юг | X — север, Y — восток ([District.md](../District.md)) |
| Навигация | У машины `UNavigationInvokerComponent` | Статический NavMesh, `UObolonDistrictTools::BuildNavigation` |
| Миникарта | Картинка из `Ground.bin` | Контуры из `District.json` |
| Проверка | `Tools\MeasureJump.ps1 -City` | `Tools\CheckDistrict.ps1` |

Район — испытательный стенд механик. Мир игры — город. Новые системы должны работать в городе; район менять без нужды не следует.

## 7. Риски

1. **Рывки при подгрузке.** Чтение файла ячейки и `Populate` идут синхронно в игровом потоке в момент появления ячейки. На этом этапе это не измерялось.
2. **Одни и те же числа в нескольких местах.** Угол сетки (−1312, −1412), шаг 168 м и 18 ячеек записаны:
   - в `Obolon.cpp` (`GridX`, `Tile`, литерал 18 в `RefreshCells` и в новых `GetCells`/`HasCell`);
   - в `Tools/build.py`;
   - в новом `Tools/UE_Regions.py`.

   Если менять сетку, менять надо везде, а потом пересобрать ячейки и регион.
3. **Имена и направления мест хранятся трижды:**
   - `Names[]` в `ObolonMap.cpp`;
   - `Yaws[]` в `Obolon.cpp`;
   - `Geo/TestDrive.json`, а теперь и `DA_Region_Obolon`, который сделан из него.

   Для мест 2–4 направления отличаются на 1–3°: в коде −89, в данных −90, −92 и −90.
4. **`AObolonCity` отвечает за слишком многое.** Каждая новая система внутри него повышает риск сломать подгрузку и движение. Поэтому реестр сделан отдельной подсистемой, а в город добавлены только два статических метода.
5. **Объекты `Supply` не привязаны к ячейкам.** Для 12 объектов это не проблема, для сотен будет.
6. **Мир World Partition `Obolon_WP` не проверен.** В нём реестр получит выгрузку ячеек через `EndPlay(RemovedFromWorld)`, но такой карты нет и это не проверялось.
7. **Git без LFS.** Ассеты (Content — 83 МБ) хранятся в обычном Git, `.git` уже весит 75 МБ. Когда арт-ассетов станет много, понадобится Git LFS.
8. **Одна высота на точку.** `Ground.bin` хранит одну высоту, многоуровневые проезды невозможны (см. Pipeline.md).
9. **Предупреждение о воде.** При запуске редактора в логе есть `LoadErrors`: нет профиля коллизии Water Body Collision. Было и до этапа 0.

## 8. Что расширять и что добавлено

**Расширять, а не заменять:**
- `AObolonCell` — только уведомления о загрузке и выгрузке (сделано на этапе 0).
- `AObolonCity` — только статические данные о сетке (`GetCells`, `HasCell`, сделано). Подгрузку не трогать.
- `UObolonStats` и `UObolonArsenal` — для будущих NPC и врагов: оба компонента уже рассчитаны на любой Pawn.
- `AObolonPickup` — первый кандидат в объекты ячеек. Подобрал — `bRemoved`, после загрузки не появляется.
- `FObolonMap` — имена мест можно брать из реестра вместо `Names[]`.

**Новые классы этапа 0** (подробно — [WorldRegistry.md](WorldRegistry.md)):

| Класс | Файл |
|---|---|
| `UObolonWorldRegistrySubsystem`, `UObolonWorldSave` | [ObolonWorldRegistrySubsystem.h](../../Source/Obolon/ObolonWorldRegistrySubsystem.h) |
| `UObolonRegionDataAsset` | [ObolonRegionDataAsset.h](../../Source/Obolon/ObolonRegionDataAsset.h) |
| `FObolonRegionPoint`, `FObolonInteriorRef`, `FObolonRegionBounds`, `FObolonCellObject`, `FObolonCellObjectState`, `IObolonCellActor` | [ObolonWorldTypes.h](../../Source/Obolon/ObolonWorldTypes.h) |
| `AObolonCellMarker` (только для проверки) | ObolonProbe.h |

**Понадобятся позже:**
- подсистема сохранений уровня GameInstance со слотами;
- появление NPC по `NPCSpawnPoints`;
- Data Asset фракций;
- уровни интерьеров.
