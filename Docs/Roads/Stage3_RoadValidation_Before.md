# Проверка дорог: до этапа 3

Ячеек 244, осей дорог 139.5 км, асфальта 545_989 м². Треугольников: земля и тротуары 326_393, асфальт 205_838, разметка 31_960.

Поперечный уклон больше 2 %: 3.144 % длины. Продольный больше 5 %: 0.982 %, больше 10 %: 0.072 %. Неровности больше 1 см: 0.884 %.

| Проверка | Норма | Критических | Крупных | Мелких | Принято | Худшее |
|---|---|---|---|---|---|---|
| `ground_above_road` | ground below the asphalt | 0 | 1 | 21 | 0 | 0.0228 m |
| `sidewalk_on_road` | no curb or sidewalk on the asphalt | 262 | 0 | 0 | 0 | 0.5526 m |
| `duplicate_surface` | one asphalt surface | 4 | 56 | 968 | 0 | 36.5625 m2 |
| `z_fighting` | surfaces at least 8 mm apart | 231 | 166 | 987 | 0 | 2583.1875 m2 |
| `joint_step` | step at a seam up to 0.005 m | 74 | 48 | 159 | 0 | 1.5823 m |
| `gap` | gap up to 0.005 m | 116 | 236 | 29 | 0 | 0.1 m |
| `hole` | asphalt along the whole axis | 0 | 0 | 5 | 0 | 1.0443 m |
| `crossfall` | crossfall up to 2 % | 16 | 17 | 190 | 0 | 34.8666 % |
| `slope` | slope up to 10 % | 4 | 14 | 23 | 0 | 35.1278 % |
| `roughness` | profile within 0.01 m of a straight 6 m | 16 | 31 | 164 | 0 | 0.2353 m |
| `marking_off_road` | markings on asphalt | 1 | 24 | 88 | 0 | 2.0625 m2 |
| `marking_height` | marking 4 to 40 mm above the asphalt | 42 | 76 | 65 | 0 | 0.6087 m |
| `side_above_top` | a side face ends at its top | 231 | 4 | 129 | 1 | 0.1481 m |
| `obstacle` | nothing stands on the asphalt | 0 | 28 | 0 | 0 | 1.0 pcs |
| `obstacle_parking` | lamps and benches of a parking lot, allowed | 0 | 0 | 1 | 0 | 1.0 pcs |
| `degenerate_triangle` | no triangles without area | 0 | 0 | 0 | 0 | — |
| `upside_down` | asphalt faces up | 0 | 0 | 0 | 0 | — |
| `bad_index` | indices inside the vertex list | 0 | 0 | 0 | 0 | — |
