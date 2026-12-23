# Реестр мира

Реестр знает о регионах карты и об игровых объектах, привязанных к ячейкам города. Город и его подгрузка остались прежними. Ячейки только сообщают реестру, что загрузились или выгрузились.

Код:
- [ObolonWorldRegistrySubsystem.h](../../Source/Obolon/ObolonWorldRegistrySubsystem.h) / [.cpp](../../Source/Obolon/ObolonWorldRegistrySubsystem.cpp)
- [ObolonRegionDataAsset.h](../../Source/Obolon/ObolonRegionDataAsset.h) / [.cpp](../../Source/Obolon/ObolonRegionDataAsset.cpp)
- [ObolonWorldTypes.h](../../Source/Obolon/ObolonWorldTypes.h)

## Почему подсистема мира

`UObolonWorldRegistrySubsystem` наследует `UWorldSubsystem`:
- **Всё в реестре относится к одной открытой карте:** координаты регионов, загруженные ячейки, живые акторы. Подсистема мира создаётся вместе с картой и исчезает вместе с ней, поэтому указатели на акторы старой карты не переживают смену карты.
- **У каждого мира в PIE свой реестр.**
- **Работает только в игре и PIE** (`DoesSupportWorldType`). В мире редактора реестра нет, и открытие карты в редакторе ничего не создаёт.
- **Ставить на карту ничего не нужно.** `UObolonWorldRegistrySubsystem::Get(this)` работает из любого объекта, в городе, в районе и в будущей карте World Partition.

Чем не подошли другие варианты:
- `UGameInstanceSubsystem` пережил бы смену карты и держал бы чужие акторы.
- Актор на карте пришлось бы не забыть поставить на каждую карту.

Состояния объектов между картами и между запусками игры — задача будущей подсистемы сохранений уровня GameInstance. Реестр уже отдаёт и принимает их как байты (`SaveCellStates` / `LoadCellStates`).

## Регион: `UObolonRegionDataAsset`

Наследует `UPrimaryDataAsset`, тип для Asset Manager — `ObolonRegion`. Ассеты лежат в `Content/Data/Regions`.

| Поле | Тип | В `DA_Region_Obolon` | Откуда |
|---|---|---|---|
| RegionId | FName | `Obolon` | — |
| DisplayName | FText | Оболонь | — |
| Level | `TSoftObjectPtr<UWorld>` | `/Game/Maps/Obolon_Test` | регион регистрируется только на этой карте |
| Bounds | `FObolonRegionBounds` | многоугольник из 104 вершин, см | `Content/Obolon/Runtime/Boundary.txt` |
| CellIds | `TArray<FIntPoint>` | 172 ячейки | файлы `Content/Obolon/Cells`, чей квадрат 168 м задевает границу |
| PointsOfInterest | `TArray<FObolonRegionPoint>` | 9 мест, `Place.1`…`Place.9` | координаты — `Places.txt`, имена и направления — `Geo/TestDrive.json` (пишет `Tools/route.py`) |
| ControllingFactionId | FName | пусто | сторон пока нет |
| NPCSpawnPoints, EnemyPosts, Shops, Safehouses | `TArray<FObolonRegionPoint>` | пусто | данных нет; придумывать координаты нельзя |
| Interiors | `TArray<FObolonInteriorRef>` | пусто | интерьеров нет |
| WorldEvents | `TArray<FName>` | пусто | событий нет |

**Места региона**, имена из `Geo/TestDrive.json`:

| ID | Имя |
|---|---|
| Place.1 | Оболонь |
| Place.2 | Мінська |
| Place.3 | Героїв Дніпра |
| Place.4 | DREAM yellow |
| Place.5 | DREAM berry |
| Place.6 | Набережна |
| Place.7 | Наталка |
| Place.8 | Богатирська |
| Place.9 | Бандери |

Направления взяты из тех же данных: −89, −90, −92, −90, 90, 52, 0, 91, 1°. Игра для телепортов пока берёт свои числа из `Yaws[]` в `Obolon.cpp`; для мест 2–4 они отличаются на 1–3°.

**Граница.** `FObolonRegionBounds` — многоугольник (`Polygon`) или, если он пуст, прямоугольник (`Box`). Координаты в сантиметрах мира. Проверка точки — тем же правилом чётности, что и `AObolonCity::InsideArea`.

**Точка.** `FObolonRegionPoint` хранит `Id`, `Category`, `DisplayName`, `Location` (см, Z = 0 значит «на земле») и `Yaw`.

**Ассет делает [Tools/UE_Regions.py](../../Tools/UE_Regions.py).** Запуск — [Tools/BuildRegions.ps1](../../Tools/BuildRegions.ps1), без окна, около 10 секунд; редактор с проектом при этом должен быть закрыт.
- Скрипт перезаписывает только поля RegionId, DisplayName, Level, Bounds, CellIds и точки с категорией `Place`. Всё остальное, что дизайнер добавит руками, сохраняется.
- Перед записью скрипт сверяет координаты мест в `TestDrive.json` и `Places.txt`. Если они расходятся, ассет не пишется.

## Регистрация

Источник — Asset Manager, без обхода всего Content. Тип объявлен в [DefaultGame.ini](../../Config/DefaultGame.ini):

```ini
[/Script/Engine.AssetManagerSettings]
+PrimaryAssetTypesToScan=(PrimaryAssetType="ObolonRegion",AssetBaseClass="/Script/Obolon.ObolonRegionDataAsset",...,Directories=((Path="/Game/Data/Regions")),Rules=(...,CookRule=AlwaysCook))
```

При старте игры (`OnWorldBeginPlay`) реестр:
1. берёт у Asset Manager список ассетов `ObolonRegion`;
2. загружает их;
3. регистрирует те, у которых `Level` совпадает с открытой картой.

В логе это строка `LogObolonWorld: Регионов зарегистрировано N, для других карт M, всего найдено K`.

**Правила `RegisterRegion`.** Ошибки пишутся в `LogObolonWorld`:
- `nullptr` или пустой `RegionId` — отказ.
- `RegionId` уже есть — отказ, первый регион остаётся. Повтор того же ассета тоже отказ.
- Нет границы — регистрируется с предупреждением, по месту его не найти.
- Точка без ID или с повторным ID — предупреждение.
- `CellIds` пуст — ячейки вычисляются по границе. Только на карте с городом; на других картах список остаётся пустым.

**Новый регион без изменений кода:**
1. Создайте Data Asset класса `ObolonRegionDataAsset` в `Content/Data/Regions` с именем `DA_Region_<Id>`.
2. Заполните `RegionId`, `Level` и границу.
3. Больше ничего не нужно: Asset Manager найдёт его сам, при упаковке он попадёт в сборку (`CookRule=AlwaysCook`).

## API

| Функция | Что делает |
|---|---|
| `RegisterRegion(Region)` | Регистрирует регион. false при ошибке. |
| `GetRegionById(Id)` | Регион или `nullptr`. |
| `GetRegionAtLocation(Location)` | Регион, внутри границы которого точка (см мира). Если подходит несколько — самый маленький. |
| `GetRegionPointsOfInterest(Id)` | Места региона. |
| `GetRegionCellIds(Id)` | Ячейки: из ассета или вычисленные по границе. |
| `IsRegionRegistered(Id)`, `GetRegionCount()` | — |
| `CellsInBounds(Bounds)`, `CellAt(Location)` | Статические: ячейки, которые задевает граница; ячейка под точкой. |

Все функции, кроме двух статических, доступны и из Blueprint.

## Объекты в ячейках

**Запись.** `FObolonCellObject` хранит:
- `ObjectId` — постоянный, по нему ищутся дубликаты и сохраняется состояние;
- `Category`;
- `ActorClass` — `TSoftClassPtr`;
- `Transform` — в сантиметрах мира;
- `Cell` — реестр вычисляет её из `Transform`.

**Состояние.** `FObolonCellObjectState`: `bRemoved` (объект уничтожен в игре) и `Values` (свои значения объекта, строки по именам).

**Интерфейс актора.** `IObolonCellActor` необязателен:
- `LoadCellState` вызывается сразу после создания, до `BeginPlay`;
- `SaveCellState` — перед выгрузкой и при сохранении.

Без интерфейса реестр помнит только, уничтожен ли объект.

**Жизненный цикл:**

```
RegisterCellObject ─ ячейка загружена? ─ да ─► Spawn ─► актор (тег = ObjectId)
AObolonCell::BeginPlay ─► NotifyCellLoaded(X,Y) ─► для каждого объекта ячейки:
        bRemoved? пропустить · уже есть живой актор? пропустить · иначе Spawn + LoadCellState
AObolonCell::EndPlay (Destroyed или RemovedFromWorld) ─► NotifyCellUnloaded(X,Y) ─►
        SaveCellState ─► Destroy (реестр помечает это как выгрузку, а не уничтожение)
Актор уничтожен в игре (Destroy не от реестра) ─► bRemoved = true, больше не создаётся
SaveCellStates ─► UObolonWorldSave (USaveGame) ─► байты
LoadCellStates ─► убранные исчезают, остальные получают значения или появляются снова
```

**Защита от дубликатов:**
- живой актор на один `ObjectId` может быть только один;
- повторное сообщение о загрузке ячейки ничего не создаёт;
- повторная регистрация того же ID — отказ.

При закрытии карты (`EndPlay` с причиной `Quit`, `LevelTransition`, `EndPlayInEditor`) реестр ничего не убирает: акторы уходят вместе с миром.

**Пример в C++:**

```cpp
FObolonCellObject Shop;
Shop.ObjectId = TEXT("Shop.Obolon.001");
Shop.Category = TEXT("Shop");
Shop.ActorClass = AMyShop::StaticClass();
Shop.Transform = FTransform(FVector(X * 100, Y * 100, Z)); // точка из данных или с карты, не придуманная
UObolonWorldRegistrySubsystem::Get(this)->RegisterCellObject(Shop);
```

Где брать объекты — следующий шаг. Например, точки региона (`Shops`, `Safehouses`) по одной на объект. Сейчас ни одного настоящего объекта в ячейках нет: такие данные не придумываются.

## Проверка

Проверку запускает `Tools\MeasureJump.ps1 -City` на карте `Obolon_Test`, результат — в `Saved\CityProbe.txt`. После проверки миникарты город проходит 9 новых строк:

| Строка | Что проверено |
|---|---|
| Реестр мира: регион Оболонь | Один регион, карта Obolon_Test. 104 вершины совпадают с Boundary.txt, 9 мест совпадают с Places.txt. 172 ячейки ассета равны вычисленным в C++ по границе. |
| Реестр мира: регион по месту | Все 9 мест и старт внутри. Угол сетки и дальняя точка снаружи. Около 9300 случайных точек дают тот же ответ, что граница города `InsideArea`. |
| Реестр мира: дубликаты отклонены | Повтор ассета, копия с тем же ID, ассет без ID и `nullptr` отклонены; регион по-прежнему один. |
| Объект ячейки появился при регистрации | Тестовая метка `AObolonCellMarker` в ячейке c07_11 появилась одна. |
| Ячейка выгружена | Игрок ушёл к месту 9 (около 1 км). Ячейка выгрузилась, метка убрана, её счётчик 7 сохранён. |
| Ячейка загружена снова | Игрок вернулся. Метка одна, счётчик 7. |
| Повторная загрузка и регистрация не дублируют | Лишний `NotifyCellLoaded` и повторный `RegisterCellObject`. |
| Сохранение и загрузка состояния объекта | Сохранение в память. Метку «уничтожили» в игре, она не вернулась. После загрузки сохранения она снова одна, счётчик 7. |
| Тестовый объект снят с учёта | `UnregisterCellObject` убрал метку. |

На карте района и на карте движения реестр регистрирует 0 регионов: у `DA_Region_Obolon` другая карта. Это видно в логах проверок.

## Чего пока нет

- Подсистемы сохранений со слотами: сейчас состояние живёт в памяти мира.
- Асинхронной загрузки классов объектов: сейчас `LoadSynchronous`, для лёгких классов этого хватает.
- Объектов, которые сами переходят из ячейки в ячейку: объект принадлежит ячейке, где зарегистрирован.
- Проверки на карте World Partition с ячейками (`Obolon_WP`): такой карты нет.
- Настоящих NPC, постов, магазинов, убежищ, интерьеров и событий.
