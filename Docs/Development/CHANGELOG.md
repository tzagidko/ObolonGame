# Журнал изменений

Новые записи добавляются сверху. У каждой задачи есть ID этапа: S0 — этап 0, буква — раздел задания.

## [2026-12-23] — S9: звуки лошади, седло, переход после прыжка

### Added

- Звуки копыт в такт шагам, фырканье и ржание. Устройство — [MountSystem.md](../Architecture/MountSystem.md#модель-и-анимации-лошади).

### Fixed

- Седло, вальтрап и подпруга не были видны: грани смотрели внутрь.
- Рывок после прыжка: при касании земли клип возвращался к середине полёта. Аллюры тоже сменяются плавнее.

## [2026-12-23] — S9: модель и анимации лошади

### Added

- Модель лошади Ruska с седлом и восемью клипами: шаг, рысь, кентер, галоп, переступание, два покоя, прыжок. Устройство — [MountSystem.md](../Architecture/MountSystem.md#модель-и-анимации-лошади).
- `UObolonHorseMotion`: смешивает клипы без Animation Blueprint.
- `Tools/Mounts`: сборка движений и импорт. Редактор импортирует лошадь сам при запуске (`Content/Python/init_unreal.py`).
- Проверка в `Tools\MeasureCity.bat`: модель, число клипов, высота седла.

### Changed

- Голова новой модели выступает на 1,6 м от середины, поэтому лошадь останавливается дальше от стен. Низкие заборы голове не мешают.

## [2026-12-23] — S9: прыжок верхом

По итогам игры: самокат застревал в узких проходах с перепадом высоты.

### Added

- Прыжок на Пробел: самокат 55 см, лошадь 120 см. Настройки `JumpHeight`, `JumpPush`. Правила — [MountSystem.md](../Architecture/MountSystem.md#проходимость).
- Проверки в `Tools\MeasureCity.bat`: прыжок на месте, яма в узком проходе, забор 80 см для лошади.

### Changed

- Экстренный тормоз и остановка лошади переехали с Пробела на Ctrl или C.
- Галоп 1150 см/с (41 км/ч) вместо 1000 (36 км/ч).
- Самокат в касании со стеной не может довернуться носом внутрь неё.

## [2026-12-23] — S9: самокаты и лошади вместо машин

Устройство — [MountSystem.md](../Architecture/MountSystem.md), статусы — [Stage9_Report.md](../Stage9_Report.md).

### Added

- Электросамокат: `AObolonScooterPawn`, `UObolonScooterMovementComponent`.
- Лошадь: `AObolonHorseCharacter`, четыре аллюра, данные для Animation Blueprint.
- Общее: `IObolonMountable`, `UObolonMountComponent`, `UObolonMountSeat`, `UObolonMountArm`, `UObolonMountSubsystem`.
- 6 самокатов и 5 лошадей в городе, список в `Config/DefaultGame.ini`.
- Реестр мира умеет переезжающие объекты и категории: `bMoved`, `Transform`, `NotifyObjectMoved`, `GetObjects`, `GetObjectPlace`.
- Проверки в `Tools\MeasureCity.bat`. Консоль: `Obolon.Scooter`, `Obolon.Horse`, `Obolon.LegacyCar`.

### Changed

| Файл | Что изменено | Зачем |
|---|---|---|
| `Obolon.*` | `AObolonPawn` переехал в `Legacy/`. Город не создаёт машину и не знает о ней | Машин в игре больше нет |
| `ObolonCharacter.*` | Компонент `Mount`, пешая раскладка включается отдельно, HUD читает транспорт через компонент | Управление верхом |
| `ObolonExplore.*` | Сохранение в поездке и возвращение в седло | Состояние транспорта |
| `ObolonMap.cpp` | Значки самоката и лошади, в том числе в выгруженных ячейках | Найти оставленный транспорт |
| `Obolon.Build.cs` | Корень модуля в путях поиска | Папка `Legacy` |
| `Tools/MeasureJump.ps1` | Слот сохранения `Probe`, запас времени 20 минут | Проверка не трогает сохранение игрока |

### Known Issues

- Модели самоката, лошади и всадника временные, из примитивов. Анимаций нет.

## [2026-12-23] — Здания из Obolon Ink 0.6

Описание, снимки и список скрытого — [Landmarks06.md](../Art/Landmarks06.md).

### Added

- **Здания:** Свято-Покровський храм с каплицей и оградой, дома рядом, кессон и павильоны в «Наталке», двор с башней и аптекой, навесы на пляже.
- **Слой `Content/Obolon/Sites`**, генератор `Tools/Landmarks/bake.py`, исходные модели `Geo/Landmarks`, код `ObolonLandmarks.*`.
- **Материалы:** `M_Gilding`, `M_Light`, `M_Lettering`, `M_Detail`, `M_Night`. Создаются при первом старте редактора.
- **Ключ игры:** `-ObolonNoSites` — город без этих зданий.

### Changed

| Файл | Что изменено | Зачем |
|---|---|---|
| `Source/Obolon/Obolon.cpp` | `ReadCell` берёт геометрию слоя вместо старых коробок, `Load` дополняет сетку в памяти, `Mat` знает секции 16–22 | Новые здания без правки исходных ячеек |
| `Content/Python/init_unreal.py` | Шаг создания пяти материалов | Ничего не запускать вручную |
| `Config/DefaultGame.ini` | `Obolon/Sites` попадает в упакованную игру | Иначе зданий в сборке не будет |

### Known Issues

- В Unreal ещё не собрано и не проверено.

## [2026-12-23] — Этап 2: интерьеры и район метро «Мінська»

Ветка `stage2-interiors`, точка возврата — тег `stage2-baseline`. Цифры, снимки и чек-лист — [Stage2_Report.md](../Stage2_Report.md).

### Added

- **Здания:** 124 дома вокруг станции на своих контурах, среди них Obolon Residences, Smart Plaza и крытый рынок.
- **Помещения:** 32, в девяти зданиях. Стоят на своих местах, загружаются по расстоянию, экранов загрузки нет.
- **Механики:** двери, замки и ключи, контейнеры, предметы, рубильники, фонарь, инвентарь, обнаружения, сохранение на `F6` и загрузка на `F7`.
- **Библиотека:** 1 151 модель, 46 звуков, материал помещений `M_Int`.
- **Инструменты:** `Tools/Interiors` — генератор, импорт, проверки ходьбой `Check.ps1`.
- **Ключ игры:** `-ObolonNoInt` — город без новых зданий и помещений.

### Changed

| Файл | Что изменено | Зачем |
|---|---|---|
| `Source/Obolon/Obolon.cpp` | Ячейка берёт замену для стен улучшенных домов и не выгружается, пока игрок внутри | Новые дома без правки исходных ячеек |
| `Source/Obolon/ObolonWorldRegistrySubsystem.*` | Состояния объектов отдаются в файл сохранения | Раньше они жили только в памяти |
| `Source/Obolon/ObolonCharacter.*` | Фонарь, шаги по поверхностям, подсказка у объекта под прицелом | Исследование помещений |
| `Config/DefaultGame.ini` | Дальность загрузки помещений, время сборки за кадр | Настройка без пересборки |
| `Tools/Interiors/Check.ps1` | Ключ `-Game` | Те же проходы в собранной игре |

### Fixed

- Крыша панельного дома: первый подъезд выходил на другую её часть, и до третьего дойти было нельзя.
- Остальные находки проверок — в [Stage2_QA.md](../Tests/Stage2_QA.md#что-нашли-проверки-и-что-исправлено).

### Verified

| Проверка | Результат |
|---|---|
| Маршрут из 25 шагов: в окне, без окна и в собранной игре | ошибок 0 |
| Сохранение, 15 шагов с перезапуском игры | ошибок 0 |
| 111 дверей с обеих сторон, 190 контейнеров, предметов и рубильников, 39 обнаружений | ошибок 0 |
| `Tools\Env\Check.ps1`, `-Only Map` | 72 из 72; ошибок 0 |
| `Tools\MeasureJump.ps1`, `-City`, `Tools\CheckDistrict.ps1 -Minutes 3` | ошибок 0 |
| `Tools\Package.ps1` | 72 из 72 в упакованной игре |

### Known Issues

Список — в [отчёте этапа](../Stage2_Report.md#известные-проблемы).

## [2026-12-22] — Подгрузка города без рывков

Ветка `stage1-environment`. Как устроено и полный замер — [CellStreaming.md](../Architecture/CellStreaming.md).

### Changed

| Файл | Что изменено | Зачем |
|---|---|---|
| `Source/Obolon/Obolon.cpp`, `Obolon.h` | Ячейки читаются в фоне, строятся и убираются по частям в пределах отведённого времени кадра | Ячейка строилась целиком в одном кадре |
| `Source/Obolon/ObolonEnvironment.*` | Точки для PCG считаются в фоне, предметы, лампы и декали ставятся через очередь | То же для слоя окружения |
| `Source/Obolon/ObolonPerf.cpp`, `Tools/Env/Perf.ps1` | Перенос и поездка считаются отдельно; в отчёте место каждого рывка и расстояние до недостроенного; `-PerfFps`, `-Extra`, маршрут `Tools/Env/routes_drive.txt` | Прежний замер смешивал перенос с дорогой |
| `Source/Obolon/ObolonProbeStation.cpp` | Отпечаток самих ячеек при обходе карты, три возврата без ожидания загрузки | Доказать, что город не изменился |

### Fixed

- Рывки в дороге: 22–23 кадра дольше 16,7 мс на 560 м → 0; 149 на 3,4 км → 1.
- Остановка при дальнем переносе: 228–613 → 33–47 мс.
- Сборка мусора каждые 1,4 с, появилась на этапе 1.5 вместе с очисткой кэша PCG.
- Запись этапа 1.2–1.5 о рывках «больше 200 мс» в поездке была неточной: их давал перенос игрока внутри замера, рывки в дороге длились до 47–68 мс.

### Verified

| Проверка | Результат |
|---|---|
| Все 244 ячейки против старой загрузки | 0 отличий, в редакторе и в упакованной игре |
| `Tools\Env\Check.ps1`, `-Only Map` | 72 из 72; ошибок 0 |
| `Tools\MeasureJump.ps1`, `-City` | ошибок 0; 197 из 197 |
| `Tools\CheckDistrict.ps1 -Minutes 3` | ошибок 0 |
| `Tools\Package.ps1` | 73 из 73 в упакованной игре |

### Known Issues

- Пиковая память в редакторской сборке выросла с 3 923 до 4 024 МБ.
- Раз в минуту движок сам собирает мусор, это один кадр около 20 мс.

## [2026-12-22] — Stage 1.2–1.5

Окружение: станция «Мінська», растительность, предметы, ориентиры. Ветка `stage1-environment` от `stage1-visual`, контрольная точка — тег `env-baseline`. Удалённого репозитория нет, ничего никуда не отправлялось.

Цифры, список файлов и способ вернуть прежнее — [Docs/Art/Stage1_EnvironmentReport.md](../Art/Stage1_EnvironmentReport.md).

### Added

- **S1.2. Станция «Мінська»:** два проходных перехода, восемь лестниц, площадь, рынок, двор — [эталон](../Art/Minska_Station_Benchmark.md).
- **S1.3. Библиотека:** 298 моделей, 5 материалов — [EnvironmentAssets.md](../Art/EnvironmentAssets.md).
- **S1.4. Город:** 7 графов PCG и правила расстановки на все 244 ячейки — [EnvironmentPCG.md](../Art/EnvironmentPCG.md), [EnvironmentComposition.md](../Art/EnvironmentComposition.md).
- **S1.5. Ориентиры:** 15 мест и 12 крупных перекрёстков — [Landmarks.md](../Art/Landmarks.md).
- **Инструменты:** `Tools/Env/Check.ps1` (станция и вся карта), `Tools/Env/Perf.ps1` (замеры), `Tools/Package.ps1` (сборка игры и её проверка).
- **Ключи игры:** `-ObolonNoEnv` — город без слоя, `-ObolonHour=` — время суток.

### Changed

| Файл | Что изменено | Зачем |
|---|---|---|
| `Source/Obolon/Obolon.cpp`, `ObolonEnvironment.*` | Слой окружения грузится и выгружается вместе с ячейкой, в тротуаре есть проёмы под лестницы | Предметы и переходы без правки ячеек |
| `M_ObolonInk` | Слабее контур на листве | Кроны сливались в чёрные пятна |
| `Config/DefaultGame.ini`, `Config/DefaultEngine.ini` | Слой, `/Game/Obolon` и `/Game/Weapons` входят в сборку; добавлен профиль столкновений Water | Упаковка игры |

### Fixed

- Дыра на оси дороги у Мінської площі. Изменилась одна ячейка из 244, `c07_08`.
- Упаковка завершалась ошибкой из-за профиля Water Body Collision.
- Оружие не попадало в упакованную игру.

### Verified

| Проверка | Результат |
|---|---|
| `Tools\Env\Check.ps1` | 66 из 66 |
| `Tools\Env\Check.ps1 -Only Map` | 244 ячейки, две генерации совпали, ошибок 0 |
| `Tools\MeasureJump.ps1`, `-City` | ошибок 0; 197 из 197 |
| `Tools\CheckDistrict.ps1 -Minutes 3` | ошибок 0 |
| `Tools\Package.ps1` | 67 из 67 в упакованной игре |

Кадр у станции: 5,84 → 7,08 мс. Поездка: 5,91 → 6,64 мс.

### Known Issues

- Вестибюль «Мінської» и спуски на «Оболонь» и «Героїв Дніпра» закрыты.
- 395 объектов карты (лавки, мусорные площадки, остановки) не поставлены: нет свободного места.
- Рывки при загрузке ячеек. Исправлены следующей записью.
- Навигация NPC в городе не проверялась.

## [2026-12-22] — Stage 1

Полноценный визуальный мир: износ материалов и новая сеть дорог. Ветка `stage1-visual` от `stage0-architecture`. Удалённого репозитория нет, ничего никуда не отправлялось.

Что изменилось в мире и как вернуть прежнее — [Docs/Art/Stage1_Changes.md](../Art/Stage1_Changes.md).

### Added

**S1-Аудит.** [Docs/Art/Stage1_Road_Audit.md](../Art/Stage1_Road_Audit.md):
- проблемы старых дорог;
- 12 тестовых точек (`Tools/stage1_views.py`);
- снимки в игре: `Tools/Shots.ps1`, `Source/Obolon/ObolonShots.cpp`, папка `Saved/Stage1/before`.

**S1-B, S1-H. Материалы (J2)** — [Docs/Art/MaterialSystem.md](../Art/MaterialSystem.md):
- `MI_*` над всеми `M_*` города;
- `M_Walls`, `M_Decal`, `MPC_ObolonWorld`;
- текстуры `T_Weather`, `T_WindowStates`, `T_Decals`;
- три состояния зданий в альфе вершин;
- 16 видов декалей;
- общая влажность на клавише G.

`M_ObolonInk` не менялся.

**S1-C, S1-D, S1-E, S1-F. Сеть дорог (J1, J3)** — [Docs/Art/RoadsAndSurfaces.md](../Art/RoadsAndSurfaces.md). Новый `Tools/roads.py`:
- цепочки дорог со скруглением изломов и шагом 1,5–3 м;
- 2275 многоугольников перекрёстков;
- кольца, носы островков, сужение половин проспекта;
- бордюры, тротуары и угловые тротуары;
- мосты с парапетом и опорами вне нижних дорог;
- разметка, 698 зебр, 152 стоп-линии.

Все спорные места — в журнале `Geo/Authoring/ManualFixes.csv`.

**Инструменты проверки:**
- `Tools/stage1_check_roads.py` — дыры, наложения, высоты по осям OSM;
- `Tools/stage1_compare_cells.py` — сравнение папок ячеек;
- `Tools/stage1_preview.py` — вид сверху без движка.

**Среда Python.** `.venv` на Python движка 3.11 с numpy, scipy, shapely, pyproj, rasterio, mapbox-earcut, networkx, Pillow. Папка в `.gitignore`.

### Changed

| Файл | Что изменено | Зачем |
|---|---|---|
| `Tools/build.py` | Дороги строит `roads.py`. Флаги `--out` и `--old-roads`. Функция `wear()`. Функция `offroad()` убирает предметы улицы с асфальта | Новая сеть, сравнение со старой, состояния зданий |
| `Source/Obolon/Obolon.cpp` | `Mat()` берёт `MI_*`, слот 7 — `M_Walls`, `WearDecals()`, клавиша G, параметр запуска `-ObolonCells=` | Материалы, декали, проверка ячеек из другой папки |
| `Content/Obolon/Cells/*.bin`, `Geo/Cells.json` | Полная пересборка (J4): 243 → 244 ячейки, 433 470 → 720 603 треугольника | Новая сеть дорог |
| `Content/CityMaterials/M_*` | Узел износа из `SourceArt/ObolonWeathering.hlsl` | Износ |

### Fixed

- Асфальт перекрёстков и сошедшихся проезжих частей лежал в два слоя и мерцал. Теперь наложений 0,28 % точек на полосах, было 1,09 %; 0,72 % в перекрёстках, было 18,3 %.
- Текстура асфальта шла полосами: UV в половинной точности. UV теперь держатся в пределах ±17.
- Светофоры, фонари, урны, скамейки и остановки из узлов OSM стояли на проезжей части. 307 отодвинуты к краю дороги, 4 остались на месте. Все случаи — в журнале.

### Verified

Все проверки — на окончательных рабочих ячейках после J4. Повторная сборка `build.py --out` даёт те же ячейки побайтно.

| Проверка | Результат |
|---|---|
| `Tools\Start.ps1 -NoLaunch` | «OK Obolon собран» |
| `Tools\MeasureJump.ps1` (карта движения) | 217 из 217, ошибок 0 |
| `Tools\MeasureJump.ps1 -City` (`Obolon_Test`) | 197 из 197, ошибок 0: ходьба, бег, прыжки, машина, телепорты, стены, вода, край района, пробежка 90 с |
| `Tools\CheckDistrict.ps1 -Bots 0` (`Obolon_District`) | 111 из 111, ошибок 0 |
| `Tools\Shots.ps1 -Out Saved\Stage1\after` | 55 снимков, пары «до / после» в `Saved/Stage1/pairs_final` |
| `Tools\stage1_check_roads.py` | Цифры — в [RoadsAndSurfaces.md](../Art/RoadsAndSurfaces.md), раздел «Проверки» |
| `Tools\stage1_compare_cells.py` | Здания, стекло, панели, река и знаки совпадают по треугольникам и координатам |

Время кадра по 55 видам, на тех же видах и том же ПК:

| Прогон | Кадр, мс | GPU, мс | Худший кадр, мс | Треугольников в кадре |
|---|---:|---:|---:|---:|
| `before` (до этапа 1) | 6,00 | 4,26 | 6,99 | 122 718 |
| `j2b` (материалы J2, старые дороги) | 6,22 | 4,45 | 7,55 | 122 718 |
| `after` (этап 1) | 5,55 | 4,04 | 6,30 | 210 911 |

Разница во времени кадра — в пределах разброса между прогонами. Замедления нет.

Прогон `j2c` дал 16,8 мс и выпадает из ряда, видимо из-за посторонней нагрузки на видеокарту. В сравнение он не взят.

### Known Issues

- `Ground.bin` хранит одну высоту: машина и появление игрока под мостом берут высоту настила. Решение (`Runtime/Decks.bin`, `SurfaceZ`) предложено в аудите, не сделано.
- Полос поворота и стрелок нет: в OSM нет `turn:lanes`.
- Тоннели (58 линий) не рисуются: глубины и порталов в данных нет.
- 42 перекрёстка из 2275 нарисованы запасным способом, без угловых тротуаров. В одном из них, у Мінської площі, на оси дыра.
- В зонах слияния съездов развязок у поверхности поперечный уклон; там 116 точек расходятся со старой высотой больше чем на 10 см.
- В 8 точках тротуар или бордюр соседней дороги заходит на ось проезжей части.
- Где у половин проспекта близко стоят узлы (Мінська площа, тестовая точка 12), полоса одной половины не сужается и на 1–1,5 м ложится на перекрёсток другой. `side_by_side` сравнивает полосы только с полосами. Это часть 138 точек наложения в перекрёстках (0,72 %); на снимке видна тонкая линия обводки вдоль дороги. Пробное сужение углов перекрёстков в этом месте не помогло и добавило 3 запасных узла, поэтому отменено.
- Высота мостов 4,4 м — константа `prepare.py`, а не данные.

## [2026-12-22] — Stage 0

Фиксация рабочей версии и подготовка архитектуры. Отправная точка — тег `baseline-working`, работа идёт в ветке `stage0-architecture`. Удалённого репозитория нет, ничего никуда не отправлялось.

### Added

**S0-A1. Резервная копия вне проекта**
- Файл: `C:\Users\radiu\Downloads\Obolon_Backup_baseline-working_2026-12-22.zip`, создан 2026-12-22 в 00:38.
- Содержимое: 1621 файл, 174,9 МБ без сжатия, 71,1 МБ в архиве.
- В копии есть: Source, Config, Content, Docs, Geo, Modules, Preview, SourceArt, Tools, файлы корня, `Binaries` (только .dll, .modules, .target), отчёты проверок `Saved/*.txt` и настройки `Saved/Config/WindowsEditor`, `Saved/Config/WorldState`.
- Исключены:
  - `Intermediate` (185 файлов);
  - `Binaries/*.pdb` (2);
  - `Saved/Logs` (101);
  - `Saved/Config/CrashReportClient` (90);
  - `Saved/Crashes` (4);
  - `Saved/ShaderDebugInfo`, `Saved/SourceControl`, `Saved/Autosaves`, `Saved/AutoScreenshot.png`;
  - `.vs`, `__pycache__`.

  `DerivedDataCache` был пуст.
- Проверка: архив распакован в отдельную папку, все файлы сверены по SHA-256, расхождений 0.

**S0-A2. Git**
- До этапа репозитория не было, Git не стоял в PATH. Использован Git 2.56.1 из Visual Studio 2022. Git LFS нет.
- `git init -b main`. Локальные настройки: `core.autocrlf false`, `core.longpaths true`. Имя автора — заглушка `Obolon (local)`; поменяйте его на своё командой `git config user.name`.
- Новые файлы: `.gitignore` (Binaries, Intermediate, DerivedDataCache, Saved, .vs, файлы IDE, `__pycache__`) и `.gitattributes` (`* -text`: байты, BOM и переводы строк хранятся как есть; .uasset, .umap, .bin и картинки — бинарные).
- Коммит `5a0a0db` «baseline-working: Obolon as shipped in Obolon_UE55_v07.zip» — 1608 файлов.
- Аннотированный тег `baseline-working`, рабочая ветка `stage0-architecture`.

**S0-B. Аудит** — [Docs/Architecture/Stage0_Audit.md](../Architecture/Stage0_Audit.md): классы, Content, генерация, подгрузка ячеек, город и район, риски, что расширять.

**S0-C. Структура контента** — [Docs/Architecture/ContentStructure.md](../Architecture/ContentStructure.md): три слоя, правила размещения и имён. Ассеты не переносились, пустых папок не создавалось.

**S0-D. Реестр мира и регион**
- Новые классы:
  - `UObolonWorldRegistrySubsystem` (`UWorldSubsystem`), `UObolonWorldSave` (`USaveGame`) — `Source/Obolon/ObolonWorldRegistrySubsystem.h/.cpp`;
  - `UObolonRegionDataAsset` (`UPrimaryDataAsset`, тип Asset Manager `ObolonRegion`) — `Source/Obolon/ObolonRegionDataAsset.h/.cpp`;
  - структуры `FObolonRegionPoint`, `FObolonInteriorRef`, `FObolonRegionBounds` — `Source/Obolon/ObolonWorldTypes.h`.
- API: `RegisterRegion`, `GetRegionById`, `GetRegionAtLocation`, `GetRegionPointsOfInterest`, `GetRegionCellIds`, `IsRegionRegistered`.
- Новый ассет `Content/Data/Regions/DA_Region_Obolon`:
  - граница — 104 вершины из `Boundary.txt`;
  - 9 мест — из `Places.txt` и `Geo/TestDrive.json`;
  - 172 ячейки — по файлам `Cells`;
  - карта — `Obolon_Test`.

  Фракция, NPC, посты, магазины, убежища, интерьеры и события пусты: данных нет.
- Новые скрипты: `Tools/UE_Regions.py` (создаёт и обновляет ассет), `Tools/BuildRegions.ps1` (запускает его без окна).
- Описание: [Docs/Architecture/WorldRegistry.md](../Architecture/WorldRegistry.md).

**S0-E. Объекты в ячейках**
- Новые типы: `FObolonCellObject`, `FObolonCellObjectState`, интерфейс `IObolonCellActor` (`ObolonWorldTypes.h`).
- Функции реестра: `RegisterCellObject`, `UnregisterCellObject`, `NotifyCellLoaded`/`NotifyCellUnloaded`, `GetCellObjectActor`, `GetCellObjectState`, `SaveCellStates`/`LoadCellStates`.
- Тестовый актор `AObolonCellMarker` (`ObolonProbe.h/.cpp`). Его ставит только проверка города.

**S0-F. Журнал** — этот файл.

### Changed

| Файл | Что изменено | Зачем |
|---|---|---|
| `Source/Obolon/Obolon.h`, `Obolon.cpp` | Добавлены `AObolonCell::EndPlay`, одна строка в конце `AObolonCell::BeginPlay`, `AObolonCity::GetCells` и `HasCell`, `#include` реестра. Только добавления, 28 строк; `RefreshCells` и `Populate` не тронуты | Ячейка сообщает реестру о загрузке и выгрузке; реестру нужна сетка ячеек |
| `Source/Obolon/ObolonProbe.h`, `ObolonProbe.cpp` | `AddRegistryChecks()` — 9 проверок после проверки миникарты; класс `AObolonCellMarker` | Проверка реестра и объектов ячеек в городе |
| `Config/DefaultGame.ini` | Раздел `[/Script/Engine.AssetManagerSettings]` с типом `ObolonRegion` | Asset Manager находит регионы в `/Game/Data/Regions` и включает их в сборку |
| `Docs/Checks.md` | В строке проверки города упомянут реестр | Описание проверок |

### Fixed

Ничего: на этом этапе ошибки не исправлялись.

### Verified

Сборка: `Tools\Start.ps1 -NoLaunch` — «OK Obolon собран», ошибок и предупреждений компилятора нет. Новые классы видит движок: Python редактора создал ассет через `unreal.ObolonRegionDataAsset`, `unreal.ObolonRegionBounds`, `unreal.ObolonRegionPoint`.

| Проверка | Результат |
|---|---|
| `Tools\BuildRegions.ps1` | Ассет создан: граница 104 точки, мест 9, ячеек 172 |
| `Tools\MeasureJump.ps1 -City` (основная карта `Obolon_Test`) | Все шаги пройдены: 197 из 197 (было 191). Ошибок 0. Все 9 новых строк реестра — OK |
| `Tools\MeasureJump.ps1` (карта движения) | Ошибок 0 |
| `Tools\CheckDistrict.ps1 -Bots 0` (`Obolon_District`) | 111 из 111, ошибок 0. В логе: «Регионов зарегистрировано 0, для других карт 1» |

Обе карты, `Obolon_Test` и `Obolon_District`, загрузились: это видно по логам проверок.

### Known Issues

- Регион и объекты ячеек не проверены на карте World Partition с ячейками (`Obolon_WP`): такой карты в проекте нет.
- Состояния объектов сохраняются только в память; слотов сохранения пока нет.
- Имена и направления мест 1–9 хранятся в трёх местах: `ObolonMap.cpp`, `Obolon.cpp` и `DA_Region_Obolon`. Для мест 2–4 направления в коде отличаются на 1–3°.
- Рывки при подгрузке ячеек (синхронное чтение .bin) не измерялись.
- При запуске редактора в логе есть `LoadErrors` о профиле коллизии Water Body Collision. Было и до этапа 0.
