# Чистый асфальт

Материал `/Game/CityMaterials/M_ObolonAsphaltClean`, экземпляр `MI_ObolonAsphaltClean`. Создаёт его [UE_RoadMaterials.py](../../Tools/UE_RoadMaterials.py):

```powershell
powershell -ExecutionPolicy Bypass -File Tools\BuildMaterials.ps1 -Script UE_RoadMaterials.py
```

Один ровный матовый цвет. Ни текстуры, ни шума, ни карты нормалей, ни цвета вершин. Он стоит на всех дорогах, перекрёстках, мостах и парковках.

| Параметр | Значение |
|---|---|
| `BaseColor` | `#414347` |
| `Metallic` | 0 |
| `Roughness` | 0,85 |
| `Specular` | 0: у сухого асфальта нет блика, поэтому низкое солнце не рисует на нём светлых пятен |
| `WetDarkening`, `WetRoughness`, `WetSpecular` | 0,62, 0,38 и 0,3: под дождём асфальт темнеет и блестит |
| `UseWear` | Выключен |

## Износ на будущее

Износ этапа 1 не удалён. Статический переключатель `UseWear` в `MI_ObolonAsphaltClean` возвращает его; тогда работают `DamageAmount`, `DirtAmount`, `RustAmount`, `BurnAmount`, `ColorVariation`, `CrackAmount`, `SurfaceWear`. Пока он выключен, эти параметры в шейдер не попадают и ничего не стоят.

Прежний `M_Asphalt` остался в проекте. Декали износа на проезжую часть больше не ставятся.

Влажность приходит из `MPC_ObolonWorld`, чернильный контур — из `M_ObolonInk`. Новой постобработки нет.
