# Источники, дата и условия использования

## Объекты и граф

© OpenStreetMap contributors. Исходные данные и производные базы на основе OSM в поставке распространяются на условиях [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). [Условия и атрибуция OpenStreetMap](https://www.openstreetmap.org/copyright). В титрах публичной версии сохраняйте читаемое указание авторства. Данные для последующей обработки включены в папку Geo.

Обе выгрузки [OpenStreetMap France](https://download.openstreetmap.fr/extracts/europe/ukraine/) имеют метку PBF 2026-12-17 02:28:51 UTC. Ниже указаны адреса обновляемых файлов. Они могут содержать другую версию. Контрольные суммы SHA-256 загруженных PBF сохранены в Geo/Kyiv.json.gz и Geo/Dnipro.geojson.

- [Киев](https://download.openstreetmap.fr/extracts/europe/ukraine/kiev-latest.osm.pbf) — городские объекты, улицы и опорные элементы.
- [Киевская область](https://download.openstreetmap.fr/extracts/europe/ukraine/kiev_oblast-latest.osm.pbf) — сборка полной геометрии [реки r66398](https://www.openstreetmap.org/relation/66398) перед обрезкой.
- Опорные станции [Оболонь](https://www.openstreetmap.org/node/5362524991), [Мінська](https://www.openstreetmap.org/node/10726000863) и [Героїв Дніпра](https://www.openstreetmap.org/node/5362526369). Остальные данные привязки приведены в Geo/Registration.json.
- Приложенный пользователем снимок image(1).webp послужил источником красной линии и пиксельных ориентиров. Текстуры спутниковой подложки и элементы картографического интерфейса в сцену не переносились.

## Высоты

[Copernicus DEM на AWS](https://registry.opendata.aws/copernicus-dem/) и [условия Copernicus](https://dataspace.copernicus.eu/explore-data/data-collections/copernicus-contributing-missions/collections-description/COP-DEM). Доступ 21 декабря 2026 года. [Использованная ячейка GLO-30](https://copernicus-dem-30m.s3.amazonaws.com/Copernicus_DSM_COG_10_N50_00_E030_00_DEM/Copernicus_DSM_COG_10_N50_00_E030_00_DEM.tif). Данные преобразованы, отфильтрованы и модифицированы для игрового рельефа.

produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved.

Лицензиар и организации, участвующие в программе Copernicus, не несут ответственности за данные и результаты их использования. Показанная высота берегов и глубина воды не предназначены для инженерных работ или навигации.

[Mapzen Terrain Tiles на AWS](https://registry.opendata.aws/terrain-tiles/), [Skadi N50E030](https://s3.amazonaws.com/elevation-tiles-prod/skadi/N50/N50E030.hgt.gz), [полная атрибуция](https://github.com/tilezen/joerd/blob/master/docs/attribution.md). Доступ 21 декабря 2026 года. Использованы для сравнения. Для европейского слоя указан вклад Copernicus EU-DEM, профинансированного Евросоюзом. Глобальные источники GMTED2010 и SRTM предоставлены U.S. Geological Survey, ETOPO1 — NOAA. Точная доля каждого источника в конкретном пикселе не установлена.

## Архитектурные ориентиры и программы

- [ТРЦ DREAM](https://dreamtown.kiev.ua/ua/contacts) — проверены адреса и взаимное расположение двух корпусов относительно станций.
- [Оболонское управление зелёных насаждений](https://obolon.kyivzelenbud.com/place/park/park-vidpochynku-natalka/) — описание дорожек и зон отдыха парка.
- [World Partition](https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-in-unreal-engine?application_version=5.5), [Landscape](https://dev.epicgames.com/documentation/en-us/unreal-engine/landscape-technical-guide-in-unreal-engine?application_version=5.5), [Water](https://dev.epicgames.com/documentation/en-us/unreal-engine/water-system-in-unreal-engine?application_version=5.5) и [Python API редактора](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/MaterialEditingLibrary?application_version=5.5) — документация Epic Games.
- Браузерная версия использует Three.js r172. Текст лицензии MIT находится в [Preview/THREE-LICENSE.txt](Preview/THREE-LICENSE.txt) и в коде демонстрации.
- Меши, разметка, материалы и шрифтовые вывески построены процедурно. Изображения фасадов сторонних авторов, ресурсы Borderlands или Saints Row и двоичные файлы Unreal Engine не включены. Номинальные цвета и вывески нужны для ориентации. Для внешнего релиза отдельно проверьте права на марки и рекламу.

## Анимация

- `Content/Obolon/Motion/A_*` — 17 клипов из [ALS-Refactored 4.15](https://github.com/Sixze/ALS-Refactored): три подъёма, кувырок, покой, присед, шаг, бег, бег влево и вправо, спринт, разгон, прыжки. Из прыжков игра берёт только долгое падение (`A_Jump_Loop`), остальное в воздухе считает код. Перенесены на скелет `SK_Rider` скриптом [UE_Retarget.py](Tools/Motion/UE_Retarget.py), там же исходные имена. Лицензия репозитория — MIT, текст и авторы: [Docs/Licenses/ALS-Refactored.txt](Docs/Licenses/ALS-Refactored.txt). Текст должен идти вместе с игрой

## Модели оружия

Все модели стволов, магазинов, гильз, ножей, ремней и кобур построены кодом: `Tools/Weapons/m_guns.py`, `m_parts.py`, `m_kits.py`. Чужих моделей среди них нет.

## Звуки оружия

- [The Free Firearm Sound Library](https://opengameart.org/content/the-free-firearm-sound-library), CC0. Записи: Ben Jaszczak, Brian Nelson, Kevin Heras, Matthew Nanney. Выстрелы:

| В игре | Запись |
|---|---|
| АК-47 | AK-47, 7,62 × 39 |
| Вулкан-М | AR-15, 5,56 |
| Beretta | Walther PPQ, 9 мм |
| Сайга | Benelli Nova, 12 калибр |
| Обрез | Mossberg 190, 12 калибр |
| Kar98k | Мосин, 7,62 × 54 |
| Гопак | СКС, 7,62 × 39, приглушён обработкой |
| Затвор Kar98k | Winchester Model 12 |

- «ak47 Kalashnikov 7.62x39 mm fully and semi automatic with pof ammunition test trial firing», канал Desert Shooting Club, YouTube, 12 января 2024 года. Затвор, магазин и щелчки АК-47; из них же, с другой высотой тона, механика остальных стволов. Лицензия и ссылка пока не вписаны: их должен дать владелец проекта.
- Револьвер, маузер C96 и ПМ: три видеоролика, названия в `SourceArt/Weapons/Stage5/manifest.json`. Creative Commons. Авторы и ссылки пока не вписаны.
- Перезарядка ПМ и C96: набор [Modern Pistols SFX](https://www.fab.com/listings/3a3822f6-8f07-4139-8d53-e93bc760f3f5) из магазина Fab, папка `Content/MW_Pistol_SK`. В проекте оставлены только записи, которые звучат в игре.
- Перезарядка обреза: файл «Shotgun Sawed Off (Sound effect).mp3», прислан владельцем проекта 29 декабря 2026 года. Автор, ссылка и лицензия пока не вписаны. Выстрелы из этого файла не взяты.

Точное место каждого отрезка в исходной записи — в `SourceArt/Weapons/Stage6/manifest.json`.

## Звуки города, ларька и лошади

Pixabay, [Content License](https://pixabay.com/en/service/license/): можно в платной игре, автора указывать не обязательно, отдельно от игры раздавать нельзя. Записи прислал владелец проекта 31 декабря 2026 года. Обрезаны, выровнены по громкости и закольцованы. Автор и номер взяты из имени файла Pixabay.

| В игре | Автор на Pixabay | Запись | Номер |
|---|---|---|---|
| `S_Amb_CityDay` | freesound_community | ambience-rural-early-evening-birds-chirping-light-wind-leaves-on-trees-rustling-near-and-light-traffic-light-footsteps-dog-barking | 17424 |
| `S_Amb_CityNight1`, `S_Amb_CityNight2` | freesound_community | quiet-city-square-night | 19743 |
| `S_Amb_Park` | freesound_community | park-ambience | 70029 |
| `S_Amb_RainStreet` | liecio | calming-rain | 257596 |
| `S_Amb_RainWindow` | freesound_community | hail-on-window-2 | 55388 |
| `S_Amb_River` | loswin23 | flowing-river-water | 459071 |
| `S_Amb_Room1` | freesound_community | room-tone | 35594 |
| `S_Amb_Room2` | freesound_community | room_tone_01 | 66691 |
| `S_Amb_Underpass` | dragon-studio | cave-ambience-1-min | 584738 |
| `S_Amb_WindStrong` | loswin23 | strong-gusting-wind | 537714 |
| `S_Amb_Yard` | farshad_hamzavi | ambience-birds-wind | 422207 |
| `S_BottleOpen`, `S_BeerPour`, `S_BeerFizz` | freesound_community | beer-bottle-open-sizzle | 76045 |
| `S_BottleSmash` | universfield | glass-bottle-smash | 277554 |
| `S_CanOpen` | freesound_community | open-cola-bottle | 38381 |
| `S_Crow1`, `S_Crow2`, `S_Crow3`, `S_Crow4` | freesound_community | crow | 64028 |
| `S_DogFar` | dragon-studio | distant-dog-barking | 472373 |
| `S_DoorSlam` | dragon-studio | door-slam | 478362 |
| `S_Fridge` | freesound_community | fridge-buzz-loop | 39612 |
| `S_Gulp` | freesound_community | gulp | 90720 |
| `S_Hiccup` | freesound_community | adult-male-hiccup | 104484 |
| `S_HorseEat` | freesound_community | horse-eating-carrot | 80476 |
| `S_HorsePat1`, `S_HorsePat2` | freesound_community | pat-on-the-shoulder | 102276 |
| `S_KioskGenerator` | l3hrja | running-generator | 163754 |
| `S_KioskWindowOpen`, `S_KioskWindowShut` | freesound_community | sliding-door-opening-and-closing | 6467 |
| `S_LeatherDraw`, `S_LeatherStow` | freesound_community | gun-draw-holster | 104734 |
| `S_MetalCreak1`, `S_MetalCreak2` | dragon-studio | groaning-metal | 511322 |
| `S_Owl1`, `S_Owl2` | freesound_community | hoot | 46198 |
| `S_Pigeons` | freesound_community | pigeons-flying | 6351 |
| `S_ShotFar1`, `S_ShotFar2` | dragon-studio | cinematic-gunshot | 653004 |
| `S_ThunderFar` | capaholiczsfx | distant-thunder | 405128 |
| `S_Tit1`, `S_Tit2`, `S_Tit3`, `S_Tit4` | freesound_community | great-tit | 69606 |
| `S_Whistle` | freesound_community | attention-whistle | 85355 |

Две присланные записи завода (`metallic-ambience`, 593615, и `creepy-industrial-sounds-ambience`, 482892) в игру не вошли: тока в городе нет, цехам гудеть не от чего. Исходные WAV в репозиторий не кладутся (`.gitignore`), лежат в `SourceArt/City/Sounds` у владельца проекта.

Семь первых записей города. Сделаны из семи mp3 владельца проекта, `Tools/Sound/loops.py`. **Откуда они и на каких условиях, пока не известно**, поэтому ни WAV, ни `.uasset` в репозиторий не кладутся, а без них игра берёт записи с Pixabay. До выхода игры автора и лицензию нужно записать сюда или удалить папку `Content/Obolon/Sound/City/First`.

| В игре | Файл | Что слышно, по спектру и программе распознавания |
|---|---|---|
| `S_Amb_Night_Hum` | 01 ночь.mp3 | низкий гул и насекомые |
| `S_Amb_Night_Crickets` | 02 ночь.mp3 | ровный стрёкот раз в 3 с |
| `S_Amb_Night_Storm` | 03 ночь.mp3 | дождь с громом |
| `S_Amb_Day_Still` | 04 день.mp3 | тишина и редкие птицы; усилена на 32 дБ, может шуметь |
| `S_Amb_Day_Birds` | 05 день.mp3 | много птиц |
| `S_Amb_Day_Wind` | 06 день.mp3 | ветер и птицы |
| `S_Amb_Day_Chirr` | 07 день.mp3 | высокий стрёкот, один круг 27,4 с; пока нигде не играет |

## Звуки машины

- Мотор (`S_Car_Idle`, `S_Car_Low`, `S_Car_Mid`, `S_Car_High`, `S_Car_Coast`, `S_Car_Start`, `S_Car_Rev`, `S_Car_Stop`, `S_Car_Stall`): [«Звук мотора УАЗ 469 (УМЗ 451М)»](https://www.youtube.com/watch?v=mDn6X9Jzimw), канал [20k rpm](https://www.youtube.com/@20k-rpm), YouTube, 7 января 2026 года. Автор разрешил использовать запись в игре и попросил указать канал; об этом сообщил владелец проекта 2 января 2027 года. Мотор смоделирован в Engine Simulator. Изменено: отрезки выровнены по оборотам, закольцованы, громкость и верхние частоты снижены. Отдельно от игры не раздавать.
- `S_Car_Asphalt`: шум, посчитан скриптом.
- Остальные `S_Car_*`: Pixabay, [Content License](https://pixabay.com/en/service/license/). Записи прислал владелец проекта 1 января 2027 года. Отдельно от игры раздавать нельзя.

В репозитории этих звуков нет: `Content/Obolon/Mounts/Van/Sound/` и `SourceArt/City/Sounds/` закрыты в `.gitignore`. Без них машина ездит молча. Wav лежат в `SourceArt/City/Sounds/Car`, в игру их кладёт `Tools/Mounts/UE_Van.py` при запуске редактора.

## Дополнительные ссылки для версии 0.2

- [SceneTextureId](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/SceneTextureId?application_version=5.5), [BlendableLocation](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/BlendableLocation?application_version=5.5) и [MaterialExpressionCustom](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/MaterialExpressionCustom?application_version=5.5) для графа туши.
- [LevelEditorSubsystem](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/LevelEditorSubsystem?application_version=5.5) и [запуск Python в редакторе](https://dev.epicgames.com/documentation/en-us/unreal-engine/scripting-the-unreal-editor-using-python?application_version=5.5) для первого уровня.
