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

## Дополнительные ссылки для версии 0.2

- [SceneTextureId](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/SceneTextureId?application_version=5.5), [BlendableLocation](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/BlendableLocation?application_version=5.5) и [MaterialExpressionCustom](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/MaterialExpressionCustom?application_version=5.5) для графа туши.
- [LevelEditorSubsystem](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/LevelEditorSubsystem?application_version=5.5) и [запуск Python в редакторе](https://dev.epicgames.com/documentation/en-us/unreal-engine/scripting-the-unreal-editor-using-python?application_version=5.5) для первого уровня.
