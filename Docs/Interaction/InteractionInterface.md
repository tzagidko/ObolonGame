# Интерфейс IObolonUsable

Код: [ObolonInteraction.h](../../Source/Obolon/ObolonInteraction.h).

## Минимум для нового объекта

Две функции:

```cpp
UCLASS()
class AMyValve : public AActor, public IObolonUsable
{
    GENERATED_BODY()
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& D) const override
    {
        ObolonUse::Fill(D, TEXT("Valve.Turn"), EObolonInteractionType::Use, INVTEXT("Повернуть"), 1.5f);
        D.DisplayName = INVTEXT("Вентиль");
        if (bRusty) ObolonUse::Deny(D, INVTEXT("Приржавел"));
    }
    virtual void OnUsed_Implementation(AActor* User) override { bOpen = !bOpen; }
};
```

В `BeginPlay` или `Setup` компонент, на который наводится прицел, отмечается: `ObolonUse::Mark(Mesh)`. Персонажа и виджет менять не нужно.

Блюпринту достаточно интерфейса `ObolonUsable` и события `OnUsed`: он показывается как «Использовать».

## Функции

| Функция | Когда вызывается | По умолчанию |
|---|---|---|
| `GetInteractionData` | При поиске, при нажатии и во время удержания | Собирает данные из старого `GetPrompt` |
| `CanInteract`, `GetInteractionText`, `GetInteractionType`, `GetInteractionDuration`, `GetInteractionDistance`, `GetInteractionPriority`, `GetInteractionIcon`, `GetInteractionFailureText` | Для блюпринтов и других систем | Берут поле из `GetInteractionData`, поэтому не расходятся с ней |
| `BeginInteraction` | Кнопка нажата, проверки пройдены | `true` |
| `Interact` | Действие закончено, один раз на нажатие | Вызывает `OnUsed` |
| `CancelInteraction` | Удержание прервано | Ничего |
| `RefuseInteraction` | Нажали, а нельзя | Звук запертого замка |
| `InteractAlternate` | Вторая клавиша, если задан `AlternateText` | Ничего |
| `GetHighlightParts` | Объект получил фокус | Все модели актора |
| `GetInteractionPoint` | Проверка дистанции и видимости; сюда же герой поворачивается и тянется | Точка попадания |
| `WantsFacing` | Перед действием: нужно ли сначала встать лицом. `Main`, `Alternate` или строка панели | `true` |

## FObolonInteractionData

| Поле | Смысл |
|---|---|
| `InteractionID` | Имя действия: `Door.Open`, `Container.Search`. Если во время удержания оно изменилось, действие отменяется |
| `ObjectID` | Постоянный ID объекта в реестре |
| `DisplayName`, `ActionText`, `Details`, `FailureText`, `AlternateText` | Тексты подсказки |
| `InteractionType` | Вид действия, от него зависит пиктограмма |
| `Duration`, `bRequiresHold`, `bCanCancel` | Удержание |
| `MaxDistance` | Сантиметры от корпуса персонажа, а не от глаз: предмет на полу и на полке берётся одинаково |
| `Priority` | 0–100, помогает выбрать из соседних объектов |
| `bEnabled`, `bShowWhenUnavailable` | Можно ли действовать и показывать ли недоступное |
| `bRequiresLineOfSight` | Не действовать сквозь стену |
| `RequiredItemID` | Чего не хватает: ключ, канистра |
| `Icon` | Своя картинка вместо пиктограммы |

## Виды и состояния

`EObolonInteractionType`: Use, Open, Close, Pickup, Search, Inspect, Enter, Exit, Unlock, Lock, SwitchOn, SwitchOff, Trade, Storage, Rest, Drive, Mount, Dismount, Repair, Activate, Deactivate, Read, Climb, Custom.

`EObolonInteractionState`: Idle, Focused, Available, Unavailable, InProgress, Completed, Cancelled, Failed.

`EObolonInteractionCancel`: Released, TooFar, LostSight, ObjectGone, Changed, OtherAction, Vehicle, Menu, PlayerState, Damage.

## Каналы коллизии

| Канал | Для чего |
|---|---|
| `Interaction` | Луч из прицела. Его останавливают стены, двери, мебель и стекло, триггеры он не замечает |
| `InteractionTarget` | Вспомогательная сфера 15 см. На неё отвечают только интерактивные объекты |
| `Drive` | Ворота и шлагбаумы, которые останавливают машину |

Каналы и ответы профилей описаны в `Config/DefaultEngine.ini`.
