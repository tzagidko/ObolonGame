# Боевая система: устройство

Этап 5. Игра целиком от третьего лица, герой — `SK_Rider`. Редкости, уровней и случайных бонусов нет.

## Компоненты

| Компонент | Файл | Отвечает за |
|---|---|---|
| `UObolonStats` | `ObolonStats` | здоровье, выносливость, пороги «мало» (30) и «критично» (15) |
| `UObolonCombatComponent` | `ObolonCombat` | единственный приём урона: зона, множитель, броня, последствия, смерть |
| `UObolonEquipmentComponent` | `ObolonEquipment` | броня и экипировка, всё видимое на теле |
| `UObolonStatusEffectComponent` | `ObolonStatusEffects` | кровотечение, оглушение, штрафы, обезболивающее |
| `UObolonMedicineComponent` | `ObolonMedicine` | лечение: время, поза, отмена |
| `UObolonArsenal` | `ObolonWeapon` | оружие в руках: выстрел, перезарядка, прицел, износ |
| `UObolonInventory` | `ObolonExplore` | вещи, экземпляры оружия, патроны, снятая экипировка |
| `UObolonMeleeComponent` | `ObolonMelee` | удары, серия, блок |
| `UObolonThrowComponent` | `ObolonThrow` | гранаты, банка, дистанционный заряд |
| `UObolonStealthComponent` | `ObolonStealth` | заметность и шум героя |
| `UObolonWeaponWheelComponent` | `ObolonWeaponWheel` | круговое меню |

Арсенал висит на персонаже, а вещи — на контроллере `AObolonPlayer`: смерть персонажа их не стирает.
Стрельба одна на все модели. Новое оружие — новый файл данных, код не нужен ([WeaponDefinitions](../Weapons/WeaponDefinitions.md)).

## Путь урона

```
пуля, клинок, кулак, взрыв, падение, кровь
  → FObolonStrike (базовый урон, вид, источник)
  → ObolonCombat::Deliver → AActor::TakeDamage
  → UObolonCombatComponent: блок → зона → броня → здоровье → последствия
  → FObolonDamageReport → интерфейс, поза, звук, ИИ
```

Другого пути нет. Подробно — [DamageSystem](DamageSystem.md).

## Смерть и контрольные точки

`UObolonCheckpointSubsystem`, `AObolonCheckpoint` (`ObolonCheckpoint`).

1. Здоровье дошло до нуля: оружие убрано из управления, меню закрыто, время игры обычное, тело падает (`StartFall`).
2. Экран смерти: причина и три строки — последняя контрольная точка (E), своё сохранение (F7), очнуться у метро «Мінська» (R).
3. Точка — это полное сохранение `UObolonSave` в отдельной ячейке `<слот>_Point`: место, здоровье, выносливость, эффекты, экипировка,
   оружие, патроны, стойки и мир. Всё возвращается вместе, поэтому один экземпляр не окажется сразу в двух местах.

В городе пять точек — бочки с огнём: двор склада, рынок, метро, «Оболонь Residences», дорога на арену. Точка срабатывает, когда герой подходит,
и по кнопке E. Пока охрана ищет или стреляет, точка не пишется.

На картах движения и района экрана смерти нет: персонаж возрождается сам, как раньше.

## Что где лежит

| Что | Где |
|---|---|
| Числа оружия, модификаций, брони | `/Game/Weapons` (файлы `DA_*`, `Attachments`, `Gear`), исходник — `Tools/Weapons/arsenal.py` |
| Зоны попадания | `UObolonHitZones`, по умолчанию под `SK_Rider` |
| Настройки меню | `Config/DefaultGame.ini`, раздел `/Script/Obolon.ObolonWeaponWheelComponent` |
| Проверки | `ObolonProbeCombat.cpp`, `ObolonProbeStealth.cpp`, [Docs/Tests](../Tests/CombatTests.md) |
