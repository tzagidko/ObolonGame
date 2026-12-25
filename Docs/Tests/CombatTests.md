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
