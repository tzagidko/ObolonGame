# Проверка дорог: после этапа 3

Ячеек 243, осей дорог 139.5 км, асфальта 621_657 м². Треугольников: земля и тротуары 1_288_543, асфальт 489_712, разметка 53_222.

Поперечный уклон больше 2 %: 0.299 % длины. Продольный больше 5 %: 1.225 %, больше 10 %: 0.004 %. Неровности больше 1 см: 0.552 %.

| Проверка | Норма | Критических | Крупных | Мелких | Принято | Худшее |
|---|---|---|---|---|---|---|
| `ground_above_road` | ground below the asphalt | 0 | 0 | 4 | 0 | 0.0074 m |
| `sidewalk_on_road` | no curb or sidewalk on the asphalt | 0 | 0 | 0 | 2 | 0.1215 m |
| `duplicate_surface` | one asphalt surface | 0 | 0 | 32 | 0 | 0.6875 m2 |
| `z_fighting` | surfaces at least 8 mm apart | 0 | 0 | 1 | 0 | 0.0625 m2 |
| `joint_step` | step at a seam up to 0.005 m | 0 | 3 | 4 | 0 | 0.0367 m |
| `gap` | gap up to 0.005 m | 0 | 0 | 0 | 2 | 0.1 m |
| `hole` | asphalt along the whole axis | 0 | 0 | 0 | 2 | 1.1095 m |
| `crossfall` | crossfall up to 2 % | 0 | 4 | 77 | 0 | 6.6469 % |
| `slope` | slope up to 10 % | 0 | 0 | 1 | 0 | 11.2895 % |
| `roughness` | profile within 0.01 m of a straight 6 m | 0 | 24 | 179 | 0 | 0.0751 m |
| `marking_off_road` | markings on asphalt | 0 | 0 | 0 | 0 | — |
| `marking_height` | marking 4 to 40 mm above the asphalt | 0 | 0 | 51 | 0 | 0.0455 m |
| `side_above_top` | a side face ends at its top | 0 | 9 | 67 | 3 | 0.1142 m |
| `obstacle` | nothing stands on the asphalt | 0 | 0 | 0 | 0 | — |
| `obstacle_parking` | lamps and benches of a parking lot, allowed | 0 | 0 | 19 | 0 | 1.0 pcs |
| `degenerate_triangle` | no triangles without area | 0 | 0 | 0 | 0 | — |
| `upside_down` | asphalt faces up | 0 | 0 | 0 | 0 | — |
| `bad_index` | indices inside the vertex list | 0 | 0 | 0 | 0 | — |
