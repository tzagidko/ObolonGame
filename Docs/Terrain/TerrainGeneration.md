# Как строится рельеф

`Tools/height.py` запускает `Tools/Terrain/terrain_build.py`. Тот собирает слои и пишет один файл высот, `Geo/Filtered.npy`. Все остальные генераторы читают только его.

## Масштабы

| Параметр в `Tools/common.py` | Значение | Что делает |
|---|---:|---|
| `XY` | 0,5 | план: метр в игре — два метра в городе |
| `TERRAIN_VERTICAL_SCALE` | 0,85 | высоты земли; дома, двери и ступени остаются в натуральную величину |

Почему 0,85 — в [TerrainComparison.md](TerrainComparison.md).

## Слои

| Слой | Модуль | Правило |
|---|---|---|
| Base Terrain | `terrain_filter.py` | пиксель тем слабее, чем больше его закрывают дома и деревья |
| Water Constraints, Riverside | `terrain_riverside.py` | край воды 6 см; откос пляжа 34 м, дикого берега 17 м, набережной 5 м |
| Park Terrain, Courtyard Terrain | `terrain_parks.py` | низкие формы; дома, дороги, площадки и вода от них свободны |
| Road Grading | `terrain_profiles.py` | одна высота на каждом перекрёстке, уклон не круче нормы своего класса |
| Крутые откосы | `terrain_constraints.py` | там, где улица и вода или тропа сходятся близко, перепад делится поровну; откос круче 60 % остаётся только у самой воды и у эстакад |
| Лестницы | `terrain_build.py` | от края дорожки до края дорожки, с плитой у обоих концов; марши и площадки идут вдоль откоса, земля под ними на полметра ниже. Где откос положе 12 %, лестницы нет |
| Building Pads | `terrain_buildings.py` | ровная площадка под каждым домом |
| Manual Corrections | `terrain_constraints.py` | ручные поправки с причиной |
| Сшивка | `terrain_constraints.py` | между закреплёнными местами — плавная поправка к основе |
| Collision Surface | `Tools/road_grading.py`, `Tools/build.py` | сетка земли и дорог, по которой ходит игрок |

### Уклоны улиц

| Класс | Предел генератора | Предел задания |
|---|---:|---:|
| Магистрали | 4 % | 5 % |
| Соединительные съезды | 5 % | 5 % |
| Жилые улицы | 6,5 % | 8 % |
| Проезды | 8 % | 10 % |
| Дорожки | 9 % | — |
| Пандусы | 10,5 % | — |

На въездах эстакад к уклону земли добавляется подъём самой дороги. Там земле оставлено только то, что не выводит сумму за 8 %.

### Места, которые поднимаются целиком

Метро «Мінська», рынок, Smart Plaza, Obolon Residences, район храма и дома с комнатами внутри сделаны под прежнюю землю: с дверями, ступенями и витринами на своих отметках. Их участки сохраняют старую форму и поднимаются вместе со всем, что на них стоит. Список — `Geo/Terrain/Rigid.json`, получившиеся подъёмы — `Geo/Terrain/Pads.json`. Генератор места узнаёт свой подъём функцией `rise()`.

## Сетка земли

Квадрат сетки равен 12 м на ровном месте и уменьшается до 1,5 м там, где земля изгибается. Дороги, трава и сетка движения берут высоты с тех же плоскостей, поэтому не расходятся с землёй.

## Пересборка

Одной командой, вместе со всеми проверками, около десяти минут:

```powershell
powershell -ExecutionPolicy Bypass -File Tools\Rebuild.ps1
```

То же по шагам. Порядок важен: каждый шаг читает файлы предыдущего.

```powershell
.venv\Scripts\python.exe Tools\height.py
```
```powershell
.venv\Scripts\python.exe Tools\build.py
```
```powershell
Remove-Item Tools\Interiors\outlines.json
```
```powershell
.venv\Scripts\python.exe Tools\Env\bake.py
```
```powershell
.venv\Scripts\python.exe Tools\validate_stairs.py
```
```powershell
.venv\Scripts\python.exe Tools\Landmarks\bake.py
```
```powershell
.venv\Scripts\python.exe Tools\Terrain\relief_shift.py Saved\Stage4\old\Ground.bin --check
```

Последняя команда пишет `Content/Obolon/Runtime/ReliefShift_0.bin` — разницу между землёй этапа 3 и нынешней. По ней игра поднимает игрока, машину, лошадей и самокаты из старых сохранений. Ей нужен `Ground.bin` этапа 3; если рабочей копии нет, он достаётся из истории:

```powershell
cmd /c "git show 56e2bb1:Content/Obolon/Runtime/Ground.bin > Ground_stage3.bin"
```

Проба другого масштаба ничего в `Geo` не меняет:

```powershell
.venv\Scripts\python.exe Tools\Terrain\terrain_build.py --scale 0.7 --out Saved\Stage4\trial
```

## Ручная правка

Строка в `Geo/Terrain/ManualHeights.csv`: место, радиус, ширина откоса, высота и причина. Сейчас ручных поправок нет.
