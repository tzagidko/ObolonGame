# Этап 3: что изменено

Ветка `stage3-roads-interaction`. Точка отката — тег `stage3-baseline` (версия v10):

```powershell
git switch --detach stage3-baseline
```

## Взаимодействие

### Новые классы

| Класс | Файл |
|---|---|
| `UObolonInteractionComponent`, `UObolonInteractionSettings`, `FObolonInteractionData` | `ObolonInteraction.h/.cpp` |
| `UObolonInteractionWidget`, `UObolonPanelWidget` | `ObolonInteractionUI.h/.cpp` |
| `AObolonGate`, `AObolonGenerator`, `AObolonDevice`, `AObolonTradePoint`, `AObolonStorage`, `AObolonRestPoint`, `AObolonNotice` | `ObolonInteract.h`, `ObolonObjects.cpp` |
| `IObolonMechanism`, `IObolonPanelSource`, `IObolonVehicle` | `ObolonInteract.h` |
| `FObolonStoreSaveState`, `FObolonGeneratorSaveState` | `ObolonInteriorTypes.h` |

### Расширены

| Класс | Что добавлено |
|---|---|
| `IObolonUsable` | 14 функций с готовыми значениями; старые `OnUsed` и `GetPrompt` работают |
| `AObolonDoor` | Раздвижные двойные, рольставни, гаражные, шлагбаум, автозакрывание, запирание ключом, управление кнопкой |
| `AObolonLootContainer` | Обыск удержанием, окно выбора |
| `AObolonSwitch` | Кнопки, рычаги, щиты, цели, источник питания |
| `AObolonCharacter` | Поиск и подсказка ушли в компонент |
| `AObolonPlayer` | Окна, геймпад, высота машины в сохранении |
| `AObolonPawn` | `IObolonUsable`, `IObolonVehicle`, ворота на канале `Drive`, два уровня дорог, проверка углов машины при повороте |
| `UObolonInteriorSubsystem` | Питание по цепочке источников |
| `AObolonCity`, `FObolonGround` | Второй уровень высот `Under.bin`, `ZNear`, `GroundZ(P, Ref)` |

Подвеска, скорость и камера машины не менялись. `AObolonCity` и `AObolonCell` остались, карта не переведена на World Partition.

### Содержимое

- 29 новых моделей: ворота, щиты, генератор, вентилятор, выключатели, сундук, раскладушка, предметы.
- 19 новых звуков.
- Материалы подсветки и ламп — `/Game/Obolon/Interaction`.
- 125 новых объектов. Каталог: [InteractiveObjects.md](../Interaction/InteractiveObjects.md).
- Новое помещение: склад `WHS`.

## Дороги

| Файл | Что делает |
|---|---|
| `Tools/road_intersections.py` | Один контур асфальта города |
| `Tools/road_profiles.py` | Высоты вдоль дорог и гладкая поверхность между ними |
| `Tools/road_mesh.py` | Сетка треугольников |
| `Tools/road_surface.py` | Бордюры, тротуары, стенки, разметка; собирает всё вместе |
| `Tools/road_grading.py` | Земля вокруг дорог, сетка `Ground.bin` |
| `Tools/road_levels.py` | Дорога под путепроводом, `Under.bin` |
| `Tools/road_terrain_mask.py` | Предметы на проезжей части |
| `Tools/stage3_validate_roads.py` | Проверка всех ячеек, отчёты и карта |
| `Tools/UE_RoadMaterials.py` | Чистый асфальт |
| `Tools/road_preview.py`, `stage3_views.py`, `stage3_sheets.py`, `stage3_tables.py` | Вид сверху, места снимков, листы «до и после», таблицы документов |
| `Tools/build.py`, `roads.py`, `height.py` | Вызывают новое, прежние ключи `--old-roads` убраны |

Перестроены все ячейки города, `Runtime/Ground.bin` и слой окружения. Фундаменты 32 фасадов подогнаны под новую землю.

## Проверки

- Тестовый игрок научился держать и отпускать кнопку, открывать окна, вести машину по точкам, измерять подскоки и зазор до асфальта, ходить боком, прыжками и пригнувшись.
- Маршруты этапа создаёт `Tools/Interiors/route3.py`.
- Результаты: [Stage3_QA.md](../Tests/Stage3_QA.md).
