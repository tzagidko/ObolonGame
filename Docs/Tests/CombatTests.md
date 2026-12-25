# Проверки боя

```
powershell -File Tools/MeasureJump.ps1 -City -Only Combat,Death,Armory,Stealth,Raid
```

Каждая часть идёт в своём процессе без окна, около минуты. Итог: `Saved/CityProbe_<часть>.txt`, строки `OK` и `FAIL`.

| Часть | Что проверяет |
|---|---|
| Combat | множители зон; пуля в голову и ногу; жилет держит, изнашивается, ломается; броня звучит как броня; кровь и бинт; наборы; взрыв и укрытие; граната; нож, тяжёлый удар, блок; меню; плечо; окно снаряжения; починка |
| Death | контрольная точка; тело; экран; загрузка и очнуться у метро; ничего не удвоилось и не пропало |
| Armory | [WeaponStorageTests](WeaponStorageTests.md) |
| Stealth, Raid | [StealthTests](StealthTests.md) |

Прежние системы:

```
powershell -File Tools/MeasureJump.ps1
powershell -File Tools/MeasureJump.ps1 -City -Only City,Scooter,Horse,Hitching,Parking,Terrain
powershell -File Tools/CheckDistrict.ps1 -Bots 0
powershell -File Tools/Env/Check.ps1
powershell -File Tools/Interiors/Check.ps1 -Jobs 4
```

Обход помещений запускается без охраны (`-ObolonNoGuards`): он проверяет двери и ящики, а не бой.

## Скорость в бою

```
powershell -File Tools/PerfArms.ps1          в редакторе
powershell -File Tools/PerfArms.ps1 -Game    в собранной игре
```

Одно окно 1920 × 1080, около минуты. Сцены идут подряд: улица, бег, очередь из автомата, дробовик, взрывы, открытое круговое меню, оружейная до и после заполнения всех мест, двор с охраной, бой с ней, уход и возврат. Прогрев не измеряется. Отчёт: `Saved/PerfArms.csv`; результаты — в [отчёте этапа](../Stage5_Report.md#производительность).
