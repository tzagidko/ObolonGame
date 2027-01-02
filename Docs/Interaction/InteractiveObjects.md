# Каталог интерактивных объектов

Места всех объектов — в `Content/Obolon/Interiors/Data/Runtime/Objects.json`. Полный список с координатами, ключами и питанием: [InteractiveObjects.csv](InteractiveObjects.csv). Обновить его: `.venv\Scripts\python.exe Tools\Interiors\catalog.py`.

## Сколько размещено

<!-- counts -->
| Объект | По заданию | Этап 2 | Сейчас |
|---|---:|---:|---:|
| Двери | 40 |  | 122 |
| Ворота | 5 |  | 7 |
| Рольставни | 4 |  | 5 |
| Обыскиваемые контейнеры | 30 |  | 129 |
| Шкафы и шкафчики | 10 |  | 12 |
| Тумбочки | 8 |  | 10 |
| Холодильники | 4 |  | 8 |
| Подбираемые предметы | 60 |  | 97 |
| Выключатели | 15 |  | 28 |
| Электрические щиты | 4 |  | 7 |
| Генераторы | 2 |  | 2 |
| Торговец | 1 |  | 0 |  <-- НЕ ХВАТАЕТ
| Хранилища | 3 |  | 7 |
| Места отдыха | 4 |  | 13 |
| Запертые двери с ключом | 8 |  | 10 |
| Ключи | 5 |  | 7 |
| Скрытые контейнеры | 6 |  | 17 |
| Интерактивное окружение | 15 |  | 56 |
| **Всего объектов** | |  | 523 |
<!-- /counts -->

Этап 4 добавил ещё 70 объектов на улицах: 24 коновязи, 31 парковку самокатов, 5 щитов зарядных станций и 10 контейнеров во дворах у храма. Они лежат отдельно, в `Content/Obolon/Runtime/Stands.json`: [MountParkingSystem.md](../Architecture/MountParkingSystem.md).

## Классы

| Класс | Что умеет | Главные параметры |
|---|---|---|
| `AObolonDoor` | Распашная, двойная, раздвижная, рольставни. Открывается от игрока, не толкает его, ждёт, если проход занят. Запирается своим ключом | `Kind`, `Key`, `Power`, `OneSide`, `Auto`, `Remote` |
| `AObolonGate` | Тяжёлая дверь с рамой: распашные, откатные, гаражные, рольставни, шлагбаум. Останавливает и персонажа, и машину | `Frame`, `Hold` |
| `AObolonLootContainer` | Обыск удержанием, потом «взять всё» или окно выбора. Не поместившееся остаётся внутри | `Table`, `Items`, `Key`, `Cache`, `Hold` |
| `AObolonPickup` | Предмет. Полный инвентарь: предмет остаётся на месте | `Item`, `Count` |
| `AObolonSwitch` | Выключатель, кнопка, рычаг, щит | `Type`, `Targets`, `Power`, `Needs` |
| `AObolonGenerator` | Нет топлива → заправить → запустить → гудит и даёт питание | `Fuel`, `Repair` |
| `AObolonDevice` | Лампа, вентилятор, телевизор, радио, вывеска | `Power`, `Use`, `Spin`, `Light` |
| `AObolonVendor` | Торговец на рынке ([Vendor.md](../Market/Vendor.md)) и бабка в ларьке ([Kiosk.md](../Market/Kiosk.md)) | `Profile` |
| `AObolonStorage` | Постоянное хранилище: положить и забрать | `Slots`, `Items` |
| `AObolonRestPoint` | Отдых 1, 3 или 6 часов: здоровье и время суток | `Heal`, `Safe` |
| `AObolonNotice` | Прочитать, осмотреть, попробовать | `Type`, `Text` |
| `AObolonInteriorEntrance` | Вход, лестница, люк | `Exit`, `Key` |
| `AObolonVan` | «Буханка»: сесть и выйти, залить бензин, починить, открыть багажник ([Van.md](../Mounts/Van.md)) | `IObolonMountable`, `IObolonPanelSource` |
| `AObolonScooterPawn`, `AObolonHorseCharacter` | Самокат и лошадь: сесть, сойти в свободное место | `IObolonMountable` |

## Главные места

| Место | Что попробовать |
|---|---|
| Склад `WHS` | Полная цепочка: канистра → генератор → щит → кнопка → промышленные ворота, вентилятор, свет |
| Рынок `MKT` | Сценарий M4: генератор рынка → щит → южные ворота, рольставни закрытой секции, вентилятор, торговец в середине зала, склад |
| Obolon Residences `RES` | Две квартиры, ключи, сейф, хранилище, ночлег на крыше |
| Smart Plaza `PLZ` | Кафе и магазины, рольставни рампы, комната охраны, тайник с сейфом |
| Дом P9, кирпичная башня `BRK`, сгоревший дом `BRN` | Квартиры с холодильниками, шкафами и тумбочками |
| Конторы `OFC`, магазины `COM`, мастерская `WRK` | Сейфы, шкафчики, ворота мастерской |
| Переход у «Мінської» `MIN` | Аварийный свет, место отдыха, схемы и объявления |

## Ключи

<!-- keys -->
| Ключ | Где лежит | Что открывает |
|---|---|---|
| `KeyFlat` | `RES.Flat72.Item.KeyFlat` | `BRN.Flat6.Door.Entry` |
| `KeyHome` | `RES.Flat72.Item.KeyHome` | `RES.Flat71.Door.Entry`, `RES.Flat71.Box.Safe` |
| `KeyMarket` | `PLZ.Service.Item.KeyMarket` | `MKT.Store.Door.Section`, `MKT.Store.Box.Safe`, `MKT.Store.Box.Showcase` |
| `KeyPlaza` | `RES.Flat71.Item.KeyPlaza` | `PLZ.Shops.Door.Watches`, `PLZ.Shops.Box.Showcase2`, `PLZ.Service.Box.HiddenSafe` |
| `KeyTech` | `RES.Item.KeyTech`, `OFC.Floor.Item.KeyTech` | `RES.Lobby.Door.Post`, `PLZ.Service.Door.Switchboard`, `PLZ.Upper.Door.Director`, `OFC.Floor.Door.Archive`, `OFC.Floor.Box.Director`, `COM.Shop.Door.Manager` |
| `KeyWarehouse` | `WRK.Hall.Item.KeyWarehouse` | `WHS.Hall.Door.Generator`, `WHS.Hall.Box.Safe` |
<!-- /keys -->

## Как добавить объект

1. В генераторе комнаты: `S.door(...)`, `f.box(...)`, `f.item(...)`; выключатели, ворота, приборы — функции в [stage3.py](../../Tools/Interiors/stage3.py).
2. `Tools\Interiors\bake.py` пересобирает помещения и `Objects.json` за 12 секунд.
3. `Tools\Interiors\sweep.py` сам создаёт маршрут, который подойдёт к новому объекту и нажмёт кнопку.
4. `Tools\Interiors\Check.ps1` проходит маршрут в игре.
