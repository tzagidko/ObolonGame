# Библиотека окружения

298 статических моделей, 177 031 треугольник на всю библиотеку. Все созданы для этого этапа скриптами Blender. Чужие ассеты не использованы, поэтому новых лицензий нет.

Папка в проекте: `/Game/Obolon`. Исходники: `Tools/Env/m_*.py` (форма), `SourceArt/Env/Meshes` (FBX), `Tools/Env/meshes.json` (размеры, треугольники, коллизии).

## Категории

| Категория | Папка | Моделей | Треугольников в модели | С коллизией |
|---|---|---|---|---|
| Улица | `Props/Street` | 32 | 44–946 | 31 |
| Двор | `Props/Courtyard` | 25 | 104–1820 | 24 |
| Мусор | `Props/Garbage` | 16 | 56–1271 | 7 |
| Обломки | `Props/Debris` | 21 | 74–1242 | 15 |
| Бытовые вещи | `Props/Household` | 19 | 158–2196 | 18 |
| Баррикады | `Props/Barricades` | 19 | 28–7896 | 19 |
| Торговля | `Props/Commercial` | 22 | 78–4122 | 12 |
| Промзона | `Props/Industrial` | 26 | 162–3176 | 25 |
| Деревья | `Vegetation/Trees` | 10 | 530–742 | 10 |
| Кусты | `Vegetation/Bushes` | 6 | 10–152 | 0 |
| Трава | `Vegetation/Grass` | 5 | 12–16 | 0 |
| Сорняки и плющ | `Vegetation/Weeds` | 9 | 6–24 | 0 |
| Сухостой и листья | `Vegetation/DeadVegetation` | 8 | 4–1378 | 4 |
| Подземный переход и входы метро | `Underpass` | 59 | 2–3048 | 34 |
| Ориентиры | `Landmarks` | 21 | 256–3272 | 19 |

## Имена

- `SM_` + категория + предмет + вариант: `SM_Street_Bench_A`, `SM_Street_Bench_Broken`.
- `T_Env_NN_имя` — рисунок поверхности, NN — номер слоя в массиве `TA_Env`.
- `M_` — основной материал, `MI_` — его вариант с настройками.
- `PCG_` — граф размещения.

Перёд модели смотрит вдоль +X. Точка опоры — центр основания на уровне земли, у настенных деталей — точка крепления.

## Материалы

| Материал | Для чего |
|---|---|
| `M_Env` | Почти все предметы. Поверхность берётся из массива `TA_Env` (16 рисунков), номер слоя и цвет записаны в вершинах модели |
| `M_EnvFoliage` | Листва, трава, плющ: двусторонний, с маской и просветом листа |
| `M_EnvSigns` | Вывески, указатели, плакаты: общий лист `T_EnvSigns`. Слабое свечение привязано к экспозиции (`EyeAdaptationInverse`), поэтому надпись одинаково читается днём, ночью и под землёй |
| `M_EnvGlow` | Светящиеся лампы |
| `M_EnvPuddle` | Лужи под потёками, декаль |

Один материал на категорию даёт один вызов отрисовки на модель, даже если в ней бетон, ржавчина и дерево вместе.

Параметры `M_Env`: `DamageAmount`, `DirtAmount`, `RustAmount`, `BurnAmount`, `ColorVariation`, `LocalWet`, `Indoor`. Влажность `Wetness` общая для города, она берётся из `MPC_ObolonWorld`.

| Вариант | Отличие от `MI_Env` |
|---|---|
| `MI_EnvClean` | грязь 0,45, ржавчина 0,35 |
| `MI_EnvIndustrial` | грязь 1,3, ржавчина 1,3 |
| `MI_EnvBurned` | обгорание 0,8, грязь 1,5 |
| `MI_EnvUnderground` | без дождевых следов сверху, грязь 1,25, разброс цвета 0,55 |
| `MI_EnvUndergroundWet` | то же, грязь 1,4 и местная влажность 0,75 |
| `MI_EnvFoliage`, `MI_EnvFoliageDry` | живая и сухая листва |

## Коллизии

- Упрощённые выпуклые оболочки `UCX_` сделаны вместе с моделью. Точная коллизия по треугольникам не используется.
- Коллизия есть у всего, обо что должен удариться персонаж или машина. У травы, листьев, бумаги, плюща, вывесок и мелких обломков её нет.
- У лестниц метро коллизия — наклонная плоскость под ступенями, поэтому подъём идёт без толчков.
- Импорт сверяет размер, сторону, число оболочек и слотов с `meshes.json`. Последний импорт: расхождений 0.

## LOD и Nanite

- У деревьев второй уровень нарисован отдельно: меньше пучков, но крупнее. Он включается при размере 0,16 экрана.
- У предметов тяжелее 240 треугольников два упрощённых уровня: 50 % при 0,22 экрана и 22 % при 0,07.
- Nanite для этих моделей выключен. Они лёгкие: самая тяжёлая — 7 896 треугольников. Для частей жилых домов Nanite пробовали 31 декабря 2026 года: кадр стал дольше на 0,4–0,7 мс, поэтому он выключен и там.
- Дальность показа, тени и ступени загрузки описаны в [EnvironmentPCG.md](EnvironmentPCG.md).

## Как использовать повторно

1. Одиночный предмет: добавить строку в правило (`Tools/Env/districts.py`, `minska.py` или `landmarks.py`) через `L.place(...)`. Функция сама проверит дорогу, воду, здание, пешеходный путь и соседей.
2. Группа предметов: добавить набор в `Tools/Env/kits.py`. Сейчас наборов 35.
3. Новая модель: функция в `Tools/Env/m_*.py`, затем сборка FBX и `Tools\Env\Import.ps1 -Step Meshes -Only имя`.
4. Новый вид износа: ещё один `MI_Env…`, а не новый основной материал.

Повторы в слое хранятся как экземпляры (ISM) по ячейкам. Отдельных Actor для мелочи нет.

## Перечень моделей

Без приставки `SM_`.

**Улица.** `Street_Bench_A`, `Street_Bench_B`, `Street_Bench_Broken`, `Street_Billboard`, `Street_Billboard_Torn`, `Street_Bin_A`, `Street_Bin_B`, `Street_Bin_Tipped`, `Street_Bollard`, `Street_Bollard_Bent`, `Street_BusStop`, `Street_BusStop_Broken`, `Street_Cabinet_A`, `Street_Cabinet_Open`, `Street_CurbBroken`, `Street_CurbStone`, `Street_Fence_A`, `Street_Fence_B`, `Street_Fence_C`, `Street_Hatch`, `Street_InfoStand`, `Street_Lamp_A`, `Street_Lamp_B`, `Street_Lamp_Broken`, `Street_Lantern`, `Street_Railing`, `Street_Railing_Bent`, `Street_Sign_Danger`, `Street_Sign_NoEntry`, `Street_Sign_Walk`, `Street_Signal`, `Street_Signal_Broken`

**Двор.** `Yard_Bars`, `Yard_Carousel`, `Yard_CarpetBar`, `Yard_Climber`, `Yard_Dryer`, `Yard_Dumpster_A`, `Yard_Dumpster_Open`, `Yard_Flowerbed_Bricks`, `Yard_Flowerbed_Round`, `Yard_Flowerbed_Tire`, `Yard_Garage`, `Yard_Goal`, `Yard_Hoop`, `Yard_Pullup`, `Yard_Sandbox`, `Yard_Seesaw`, `Yard_Shed`, `Yard_Shelter`, `Yard_Slide`, `Yard_Swing`, `Yard_Swing_Broken`, `Yard_TableSet`, `Yard_Tower`, `Yard_Tower_Broken`, `Yard_WasteArea`

**Мусор.** `Trash_Bag_A`, `Trash_Bag_B`, `Trash_Bags`, `Trash_Bottles`, `Trash_Cans`, `Trash_Carton_A`, `Trash_Carton_Flat`, `Trash_Carton_Open`, `Trash_Carton_Stack`, `Trash_Litter_L`, `Trash_Litter_M`, `Trash_Litter_S`, `Trash_Newspapers`, `Trash_Paper`, `Trash_Pile`, `Trash_Plastic`

**Обломки.** `Debris_Beam`, `Debris_BrickHeap`, `Debris_Bricks_A`, `Debris_Bricks_B`, `Debris_Chunk_A`, `Debris_Chunk_B`, `Debris_Chunk_C`, `Debris_Chunk_D`, `Debris_Metal_A`, `Debris_Metal_B`, `Debris_PanelCorner`, `Debris_Plaster_A`, `Debris_Plaster_B`, `Debris_Rebar`, `Debris_Rubble_L`, `Debris_Rubble_M`, `Debris_Rubble_S`, `Debris_Slab_A`, `Debris_Slab_B`, `Debris_Tiles_A`, `Debris_Tiles_B`

**Бытовые вещи.** `Home_Armchair`, `Home_Bed`, `Home_Camp`, `Home_Chair`, `Home_Chair_Broken`, `Home_Fridge`, `Home_Fridge_Open`, `Home_Kitchen`, `Home_Mattress`, `Home_Sofa_A`, `Home_Sofa_Torn`, `Home_Stove`, `Home_Supplies`, `Home_TV`, `Home_Table`, `Home_Table_Broken`, `Home_Wardrobe`, `Home_Wardrobe_Fallen`, `Home_Washer`

**Баррикады.** `Barr_Block_A`, `Barr_Block_B`, `Barr_Boom`, `Barr_Booth`, `Barr_Hedgehog`, `Barr_Jersey`, `Barr_Jersey_Striped`, `Barr_PalletWall`, `Barr_Sandbags_Corner`, `Barr_Sandbags_Line`, `Barr_Sandbags_Low`, `Barr_Shield_A`, `Barr_Shield_B`, `Barr_Shield_C`, `Barr_Tires`, `Barr_Tires_Wall`, `Barr_Wood_A`, `Barr_Wood_B`, `Barr_Wood_C`

**Торговля.** `Comm_AdPillar`, `Comm_Awning`, `Comm_Crates_A`, `Comm_Crates_B`, `Comm_Kiosk_A`, `Comm_Kiosk_B`, `Comm_Kiosk_Ruined`, `Comm_MarketGate`, `Comm_Shutter`, `Comm_Shutter_Dented`, `Comm_Sign_Bread`, `Comm_Sign_Coffee`, `Comm_Sign_Flowers`, `Comm_Sign_Keys`, `Comm_Sign_Market`, `Comm_Sign_Press`, `Comm_Sign_Products`, `Comm_Sign_Repair`, `Comm_Stall_A`, `Comm_Stall_B`, `Comm_Stall_Broken`, `Comm_Window_Broken`

**Промзона.** `Ind_Barrel_A`, `Ind_Barrel_B`, `Ind_Barrel_Tipped`, `Ind_Barrels`, `Ind_Cabinet`, `Ind_Compressor`, `Ind_Container_A`, `Ind_Container_B`, `Ind_Container_Open`, `Ind_Crate_A`, `Ind_Crate_B`, `Ind_Crates`, `Ind_Fence`, `Ind_Fence_Torn`, `Ind_Ladder`, `Ind_MeshFence`, `Ind_Pallet`, `Ind_PalletStack`, `Ind_PipeBridge`, `Ind_PipeElbow`, `Ind_PipeRun`, `Ind_PipeStack`, `Ind_Platform`, `Ind_Reel`, `Ind_Scrap`, `Ind_Tank`

**Деревья.** `Tree_Birch_A`, `Tree_Birch_B`, `Tree_Chestnut_A`, `Tree_Chestnut_B`, `Tree_Lime_A`, `Tree_Lime_B`, `Tree_Maple_A`, `Tree_Maple_B`, `Tree_Poplar_A`, `Tree_Poplar_B`

**Кусты.** `Shrub_A`, `Shrub_B`, `Shrub_C`, `Shrub_Dry`, `Shrub_Hedge`, `Shrub_Thicket`

**Трава.** `Grass_A`, `Grass_B`, `Grass_Reed`, `Grass_Tall_A`, `Grass_Tall_B`

**Сорняки и плющ.** `Ivy_Wall_A`, `Ivy_Wall_B`, `Weed_Burdock`, `Weed_Crack`, `Weed_CurbRow`, `Weed_Flowers`, `Weed_FlowersLow`, `Weed_Goldenrod`, `Weed_Nettle`

**Сухостой и листья.** `Dead_Branches`, `Dead_Log`, `Dead_Stump`, `Dead_Tree_A`, `Dead_Tree_B`, `Leaves_A`, `Leaves_B`, `Leaves_Row`

**Подземный переход и входы метро.** `Under_Barrier`, `Under_CableTray`, `Under_CanopyB_L`, `Under_CanopyB_S`, `Under_CanopyHeroiv`, `Under_CanopyObolon`, `Under_Canopy_L`, `Under_Canopy_S`, `Under_CeilingB_28`, `Under_CeilingB_36`, `Under_Ceiling_28`, `Under_Ceiling_36`, `Under_ElectricBox`, `Under_Floor_28`, `Under_Floor_36`, `Under_Grille`, `Under_HallDoors`, `Under_HallStair`, `Under_InfoPanel`, `Under_LampWork`, `Under_Lamp_Cold`, `Under_Lamp_Fallen`, `Under_Lamp_Off`, `Under_Lamp_On`, `Under_Landing`, `Under_Lintel`, `Under_Mark_Exit`, `Under_Mark_Left`, `Under_Mark_No`, `Under_Mark_Right`, `Under_Pilaster`, `Under_Pipe`, `Under_PosterFrame_A`, `Under_PosterFrame_B`, `Under_PosterFrame_C`, `Under_Pylon`, `Under_RailFlat`, `Under_RailStair`, `Under_RailStair_L`, `Under_ShaftEnd`, `Under_ShaftWall_A`, `Under_ShaftWall_B`, `Under_Shop_Boarded`, `Under_Shop_Closed`, `Under_Shop_Half`, `Under_Sign_Closed`, `Under_Sign_Exit_Both`, `Under_Sign_Exit_L`, `Under_Sign_Exit_R`, `Under_Sign_Exit_Up`, `Under_Sign_Hall_L`, `Under_Sign_Hall_R`, `Under_Stair9`, `Under_TechDoor`, `Under_Threshold`, `Under_WallShort`, `Under_Wall_A`, `Under_Wall_B`, `Under_Wall_C`

**Ориентиры.** `Land_Beacon`, `Land_Boat`, `Land_BrewBarrel`, `Land_BrewGate`, `Land_BrewStack`, `Land_BrewTanks`, `Land_Buoy`, `Land_Cart`, `Land_Crane`, `Land_DreamPortal_Berry`, `Land_DreamPortal_Yellow`, `Land_Gazebo`, `Land_MetroCar`, `Land_ParkArch`, `Land_Pier`, `Land_QuayRail`, `Land_QuayRail_Broken`, `Land_TowerBanner`, `Land_Watchpost`, `Land_WaterTower`, `Land_WorksGate`
