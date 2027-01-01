#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InputCoreTypes.h"
#include "UObject/Interface.h"
#include "ObolonInteriorTypes.h"
#include "ObolonInteraction.generated.h"

class UMaterialInterface;
class UMeshComponent;
class UPrimitiveComponent;
class USoundBase;
class UTexture2D;

/**
 * Единая система взаимодействия: Docs/Interaction/InteractionSystem.md.
 *   IObolonUsable               объект сам описывает своё действие (FObolonInteractionData) и выполняет его
 *   UObolonInteractionComponent персонаж: что под прицелом, удержание кнопки, отмена, события
 *   UObolonInteractionWidget    подсказка у прицела (ObolonInteractionUI.h), живёт на событиях компонента
 *   UObolonCardWidget           панель на ПКМ: имя, состояние и до пяти действий (FObolonCard)
 */

/** Что произойдёт. Новый вид действия добавляется сюда или через Custom: персонаж о видах ничего не знает. */
UENUM(BlueprintType)
enum class EObolonInteractionType : uint8
{
    None, Use, Open, Close, Pickup, Search, Inspect, Enter, Exit, Unlock, Lock, SwitchOn, SwitchOff, Trade, Storage, Rest,
    Drive, Mount, Dismount, Repair, Activate, Deactivate, Read, Climb, Custom
};

UENUM(BlueprintType)
enum class EObolonInteractionState : uint8 { Idle, Focused, Available, Unavailable, InProgress, Completed, Cancelled, Failed };

/** Почему действие прервано. */
UENUM(BlueprintType)
enum class EObolonInteractionCancel : uint8 { Released, TooFar, LostSight, ObjectGone, Changed, OtherAction, Vehicle, Menu, PlayerState, Damage };

/** Всё, что нужно знать о действии прямо сейчас. Заполняет объект, к виду объекта структура не привязана. */
USTRUCT(BlueprintType)
struct OBOLON_API FObolonInteractionData
{
    GENERATED_BODY()
    /** Действие: Door.Open, Container.Search… По смене этого имени во время удержания действие отменяется. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FName InteractionID;
    /** Постоянный ID объекта в реестре мира. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FName ObjectID;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FText ActionText;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") EObolonInteractionType InteractionType = EObolonInteractionType::None;
    /** Секунды удержания. 0 — сразу по нажатию. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=0)) float Duration = 0;
    /** Сантиметры от корпуса игрока (а не от глаз): до предмета на полу и на полке одинаково. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon", meta=(ClampMin=0)) float MaxDistance = 250;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") int32 Priority = 50;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") bool bEnabled = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") bool bRequiresHold = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") bool bCanCancel = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") bool bRequiresLineOfSight = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") bool bShowWhenUnavailable = true;
    /** Подробности под действием: что лежит в открытом ящике. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FText Details;
    /** Почему нельзя: «Заперто», «Нет питания». */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FText FailureText;
    /** Своя картинка. Пусто — рисованная пиктограмма вида действия. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") TSoftObjectPtr<UTexture2D> Icon;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FName RequiredItemID;
    /** Второе действие на отдельной клавише («Запереть»). Пусто — его нет. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Obolon") FText AlternateText;

    bool IsShown() const { return bEnabled || bShowWhenUnavailable; }
    bool SameAs(const FObolonInteractionData& O) const
    {
        return InteractionID == O.InteractionID && ObjectID == O.ObjectID && bEnabled == O.bEnabled && InteractionType == O.InteractionType && RequiredItemID == O.RequiredItemID && Duration == O.Duration
            && DisplayName.EqualTo(O.DisplayName) && ActionText.EqualTo(O.ActionText) && FailureText.EqualTo(O.FailureText) && Details.EqualTo(O.Details) && AlternateText.EqualTo(O.AlternateText);
    }
};

/** Строка панели на ПКМ. */
struct FObolonCardAction
{
    /** Main — то же, что кнопка действия, Alternate — вторая клавиша, остальное объект понимает сам. */
    FName Id;
    FText Text;
    /** Почему сейчас нельзя. Пусто — можно. */
    FText Why;
    EObolonInteractionType Type = EObolonInteractionType::Use;
    /** Секунды удержания ПКМ после выбора. 0 — сразу. */
    float Hold = 0;
};

/** Панель на ПКМ: что это, в каком состоянии и что с ним сделать. */
struct FObolonCard
{
    static constexpr int32 MaxActions = 5;
    FText Name, About, State;
    /** Деления под состоянием: доверие лошади. Меньше нуля — их нет. */
    int32 Pips = -1, PipsMax = 3;
    /** Полоса под состоянием, 0–1: заряд или целость. Меньше нуля — нет. */
    float Bar = -1;
    TArray<FObolonCardAction> Actions;
    void Add(FName Id, EObolonInteractionType Type, const FText& Text, const FText& Why = FText(), float Hold = 0) { if (Actions.Num() < MaxActions) Actions.Add({Id, Text, Why, Type, Hold}); }
};

/** Начальные значения дистанций, приоритетов и длительностей. Правятся в Config/DefaultGame.ini, [/Script/Obolon.ObolonInteractionSettings]; отдельный объект меняет их параметрами Hold, Reach, Priority. */
UCLASS(Config=Game, DefaultConfig)
class OBOLON_API UObolonInteractionSettings : public UObject
{
    GENERATED_BODY()
public:
    static const UObolonInteractionSettings& Get() { return *GetDefault<UObolonInteractionSettings>(); }
    UPROPERTY(Config, EditAnywhere, Category="Search") float SearchDistance = 350;
    UPROPERTY(Config, EditAnywhere, Category="Search") float SphereRadius = 15;
    /** Проверок в секунду. При нажатии проверка идёт заново. */
    UPROPERTY(Config, EditAnywhere, Category="Search") float SearchRate = 25;
    UPROPERTY(Config, EditAnywhere, Category="Search") float HideDelay = .12f;
    /** Насколько новый объект должен быть лучше выбранного, чтобы его сменить. */
    UPROPERTY(Config, EditAnywhere, Category="Search") float Stickiness = .22f;
    /** Во время удержания можно отойти ещё на столько. */
    UPROPERTY(Config, EditAnywhere, Category="Search") float HoldSlack = 45;
    UPROPERTY(Config, EditAnywhere, Category="Search") bool bCancelOnDamage = false;
    UPROPERTY(Config, EditAnywhere, Category="Search") bool bHighlight = true;

    UPROPERTY(Config, EditAnywhere, Category="Distance") float UsualDistance = 250;
    UPROPERTY(Config, EditAnywhere, Category="Distance") float ItemDistance = 180;
    UPROPERTY(Config, EditAnywhere, Category="Distance") float DoorDistance = 230;
    UPROPERTY(Config, EditAnywhere, Category="Distance") float VehicleDistance = 300;

    /** Панель на ПКМ открывается не дальше этого, см. */
    UPROPERTY(Config, EditAnywhere, Category="Card") float CardDistance = 300;
    /** Ближе этого встревоженная охрана — уже бой, см; и столько секунд после раны панель не открывается. */
    UPROPERTY(Config, EditAnywhere, Category="Card") float CardFightDistance = 4000;
    UPROPERTY(Config, EditAnywhere, Category="Card") float CardAfterHurt = 4;

    UPROPERTY(Config, EditAnywhere, Category="Hold") float HoldBox = .7f;
    UPROPERTY(Config, EditAnywhere, Category="Hold") float HoldWardrobe = 1;
    UPROPERTY(Config, EditAnywhere, Category="Hold") float HoldLarge = 1.5f;
    UPROPERTY(Config, EditAnywhere, Category="Hold") float HoldGate = 2;
    UPROPERTY(Config, EditAnywhere, Category="Hold") float HoldMechanism = 1.5f;
    UPROPERTY(Config, EditAnywhere, Category="Hold") float HoldGenerator = 2.5f;
    UPROPERTY(Config, EditAnywhere, Category="Hold") float HoldUnlock = .5f;
    UPROPERTY(Config, EditAnywhere, Category="Hold") float HoldRest = 1;

    UPROPERTY(Config, EditAnywhere, Category="Priority") int32 PriorityItem = 100;
    UPROPERTY(Config, EditAnywhere, Category="Priority") int32 PrioritySwitch = 90;
    UPROPERTY(Config, EditAnywhere, Category="Priority") int32 PriorityLock = 85;
    UPROPERTY(Config, EditAnywhere, Category="Priority") int32 PriorityContainer = 80;
    UPROPERTY(Config, EditAnywhere, Category="Priority") int32 PriorityDoor = 70;
    UPROPERTY(Config, EditAnywhere, Category="Priority") int32 PriorityStorage = 65;
    UPROPERTY(Config, EditAnywhere, Category="Priority") int32 PriorityTrade = 60;
    UPROPERTY(Config, EditAnywhere, Category="Priority") int32 PriorityVehicle = 55;
    UPROPERTY(Config, EditAnywhere, Category="Priority") int32 PriorityRest = 40;

    /** Клавиши и кнопки геймпада. Подсказка показывает ту, что назначена устройству, которым игрок пользовался последним. */
    UPROPERTY(Config, EditAnywhere, Category="Keys") TArray<FKey> InteractKeys = {EKeys::E, EKeys::Gamepad_FaceButton_Left};
    UPROPERTY(Config, EditAnywhere, Category="Keys") TArray<FKey> CancelKeys = {EKeys::Escape, EKeys::Gamepad_FaceButton_Right};
    UPROPERTY(Config, EditAnywhere, Category="Keys") TArray<FKey> AlternateKeys = {EKeys::X, EKeys::Gamepad_FaceButton_Top};
    /** Короткая надпись для подсказки: «E», «X». */
    static FText KeyText(const TArray<FKey>& Keys, bool bGamepad);
    static bool JustPressed(const class APlayerController* PC, const TArray<FKey>& Keys);
};

UINTERFACE(BlueprintType)
class UObolonUsable : public UInterface { GENERATED_BODY() };

/**
 * Всё, на что действует кнопка «взаимодействие». Новому объекту достаточно GetInteractionData и OnUsed.
 * Старый объект с парой OnUsed + GetPrompt работает без правок: GetInteractionData по умолчанию собирает данные из GetPrompt.
 * Блюпринт, у которого есть только событие OnUsed, показывается как «Использовать» (ObolonUse::Describe).
 */
class OBOLON_API IObolonUsable
{
    GENERATED_BODY()
public:
    /** Действие выполнено (этап 1). Вызывает Interact. */
    UFUNCTION(BlueprintNativeEvent, Category="Obolon") void OnUsed(AActor* User);
    /** Подсказка этапа 2: слово из короткого списка и имя. */
    virtual EObolonPrompt GetPrompt(const AActor* User, FText& Name) const { return EObolonPrompt::None; }

    /** Главный источник: всё об действии одним разом. Остальные функции читают отсюда. */
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const;
    virtual bool CanInteract(const AActor* User) const { return Ask(User).bEnabled; }
    virtual FText GetInteractionText(const AActor* User) const { return Ask(User).ActionText; }
    virtual EObolonInteractionType GetInteractionType(const AActor* User) const { return Ask(User).InteractionType; }
    virtual float GetInteractionDuration(const AActor* User) const { return Ask(User).Duration; }
    virtual float GetInteractionDistance(const AActor* User) const { return Ask(User).MaxDistance; }
    virtual int32 GetInteractionPriority(const AActor* User) const { return Ask(User).Priority; }
    virtual TSoftObjectPtr<UTexture2D> GetInteractionIcon(const AActor* User) const { return Ask(User).Icon; }
    virtual FText GetInteractionFailureText(const AActor* User) const { return Ask(User).FailureText; }

    /** Кнопку нажали, действие началось. false — объект отказал. */
    virtual bool BeginInteraction(AActor* User) { return true; }
    /** Действие закончено. Ровно один раз на одно нажатие. */
    virtual void Interact(AActor* User);
    /** Удержание прервано: вернуть всё, что изменил BeginInteraction. */
    virtual void CancelInteraction(AActor* User, EObolonInteractionCancel Why) {}
    /** Нажали, а нельзя: звук запертого замка и тому подобное. */
    virtual void RefuseInteraction(AActor* User);
    /** Вторая клавиша, если в данных есть AlternateText. */
    virtual void InteractAlternate(AActor* User) {}
    /** Панель на ПКМ. По умолчанию — из GetInteractionData: основное действие и второе. */
    virtual void FillCard(const AActor* User, FObolonCard& Card) const;
    /** Выбрана строка панели, кроме Main и Alternate: их выполняют Interact и InteractAlternate. */
    virtual void PickAction(AActor* User, FName Id) {}
    /**
     * Герой стоит к предмету спиной: повернуться лицом до этого действия. Main — кнопка действия, Alternate — вторая клавиша, остальное — строки панели.
     * false — поворачивает сам предмет (ласка, чехол, лавка) или героя при этом не видно (машина). Тогда и рука к предмету не тянется.
     */
    virtual bool WantsFacing(const AActor* User, FName Action) const { return true; }
    /** false — панели нет, ПКМ остаётся прицелом и блоком. */
    virtual bool HasCard() const { return true; }
    /** Что подсветить под прицелом: подвижная часть, а не всё здание. По умолчанию все модели актора. */
    virtual void GetHighlightParts(TArray<UMeshComponent*>& Parts) const;
    /** Точка, видимость которой проверяется: сам предмет, а не шар вокруг него. */
    virtual FVector GetInteractionPoint(const FVector& Hit) const { return Hit; }

private:
    FObolonInteractionData Ask(const AActor* User) const { FObolonInteractionData D; GetInteractionData(User, D); return D; }
};

namespace ObolonUse
{
    /** Каналы из Config/DefaultEngine.ini. Луч: останавливают стены, двери, мебель, стекло. Цель: отзываются только интерактивные объекты. */
    constexpr ECollisionChannel Ray = ECC_GameTraceChannel1, Target = ECC_GameTraceChannel2;
    /** Останавливает машину: ворота и шлагбаумы. Остальное решает сетка карты. */
    constexpr ECollisionChannel Drive = ECC_GameTraceChannel3;
    /** Компонент видят и луч, и вспомогательная сфера. bSolid false — луч проходит насквозь (зона вокруг мелкого предмета). */
    OBOLON_API void Mark(UPrimitiveComponent* C, bool bSolid = true);
    /** Данные любого актора с IObolonUsable, в том числе блюпринта. false — интерфейса нет. */
    OBOLON_API bool Describe(const AActor* Actor, const AActor* User, FObolonInteractionData& Data);
    /** Заготовка: вид действия, слово, длительность. */
    OBOLON_API void Fill(FObolonInteractionData& D, const TCHAR* Id, EObolonInteractionType Type, const FText& Action, float Hold = 0);
    /** Панель любого актора с IObolonUsable. false — её нет. */
    OBOLON_API bool FillCard(const AActor* Actor, const AActor* User, FObolonCard& Card);
    OBOLON_API void Deny(FObolonInteractionData& D, const FText& Why, FName Item = NAME_None);
}

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FObolonTargetChanged, AActor*, Target, const FObolonInteractionData&, Data);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FObolonTargetAvailable, AActor*, Target, bool, bAvailable, const FObolonInteractionData&, Data);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FObolonActionStarted, AActor*, Target, float, Duration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FObolonActionProgress, AActor*, Target, float, Progress);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FObolonActionCompleted, AActor*, Target, FName, ObjectID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FObolonActionCancelled, AActor*, Target, EObolonInteractionCancel, Why);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FObolonActionFailed, AActor*, Target, const FText&, Reason);

/** Поиск объекта под прицелом и выполнение действий. Один на персонажа; сами объекты для этого не тикают. */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonInteractionComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UObolonInteractionComponent();
    /** Компонент игрока, который ведёт персонажа. */
    static UObolonInteractionComponent* Get(const UObject* Context);

    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonTargetChanged OnInteractionTargetChanged;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonTargetAvailable OnInteractionAvailable;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonActionStarted OnInteractionStarted;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonActionProgress OnInteractionProgress;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonActionCompleted OnInteractionCompleted;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonActionCancelled OnInteractionCancelled;
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonActionFailed OnInteractionFailed;

    /** Лучший объект прямо сейчас. Ничего не меняет. */
    AActor* FindInteractionTarget(FObolonInteractionData* Data = nullptr, FVector* Point = nullptr) const;
    /** Ищет и переводит фокус. bNow — не ждать задержки исчезновения. */
    void UpdateInteractionTarget(bool bNow = false);
    void SetFocusedObject(AActor* Object, const FObolonInteractionData& Data);
    void ClearFocusedObject();
    /** Можно ли действовать на объект: жив, близко, виден, разрешён. Why — чего не хватает. */
    bool ValidateInteraction(const AActor* Object, FObolonInteractionData& Data, FText& Why, float Slack = 0) const;
    /** Нажатие. true, если действие началось или уже выполнено. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool StartInteraction();
    /** Отпускание кнопки. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void StopInteraction();
    UFUNCTION(BlueprintCallable, Category="Obolon") void CancelInteraction(EObolonInteractionCancel Why);
    UFUNCTION(BlueprintCallable, Category="Obolon") bool StartAlternate();
    void UpdateInteractionProgress(float Dt);

    // ---------------------------------------------------------------- Панель на ПКМ
    /** ПКМ нажата: открывает панель объекта под взглядом. false — в руках оружие, рядом бой, смотреть не на что, далеко или за стеной. */
    bool OpenCard();
    void CloseCard();
    bool IsCardOpen() const { return bCard; }
    const FObolonCard& GetCard() const { return Card; }
    AActor* GetCardObject() const { return bCard ? Focus.Get() : nullptr; }
    int32 GetCardRow() const { return CardRow; }
    void MoveCard(int32 Step);
    /** Выполняет строку: Row или выбранную. */
    /** Почему панель сейчас не откроется, одной строкой для проверок. */
    FString TellCard() const;
    bool PickCard(int32 Row = INDEX_NONE);
    /** Ход удержания выбранной строки, 0–1; строка, на которой отказано, вздрагивает. */
    float GetCardProgress() const { return CardHold > 0 && Card.Actions.IsValidIndex(CardRow) ? FMath::Clamp(CardHeld / CardHold, 0.f, 1.f) : 0; }
    float GetCardShake() const { return CardShake; }
    /** Оружие убрано и рядом нет боя. */
    bool IsCalm() const;

    UFUNCTION(BlueprintPure, Category="Obolon") const FObolonInteractionData& GetCurrentInteractionData() const { return Current; }
    UFUNCTION(BlueprintPure, Category="Obolon") AActor* GetFocusedObject() const { return Focus.Get(); }
    UFUNCTION(BlueprintPure, Category="Obolon") EObolonInteractionState GetState() const { return State; }
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsInteracting() const { return State == EObolonInteractionState::InProgress; }
    UFUNCTION(BlueprintPure, Category="Obolon") float GetProgress() const { return Current.Duration > 0 ? FMath::Clamp(Held / Current.Duration, 0.f, 1.f) : 0; }
    /** Меню, карта, посадка в машину: пока true, ничего не ищется. */
    UFUNCTION(BlueprintCallable, Category="Obolon") void SetBlocked(bool bIn, EObolonInteractionCancel Why = EObolonInteractionCancel::Menu);
    /** Для проверок: сколько трассировок сделано, сколько раз сменился фокус, сколько действий выполнено. */
    int32 GetTraces() const { return Traces; }
    int32 GetSwitches() const { return Switches; }
    int32 GetCompleted() const { return Done; }
    /** Нажали, герой стоял спиной и сейчас поворачивается; действие будет, как только повернётся. */
    bool IsTurning() const { return bool(Turned); }
    /** Место под взглядом: к нему герой поворачивается и тянется. */
    const FVector& GetFocusPoint() const { return FocusPoint; }

    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

protected:
    virtual void BeginPlay() override;

private:
    struct FFound { AActor* Actor = nullptr; FObolonInteractionData Data; FVector Point = FVector::ZeroVector; float Score = 0; bool bDirect = false, bLooked = true; };
    void Search(FFound& Best) const;
    bool Look(FVector& From, FVector& Dir) const;
    bool Sees(const AActor* Object, const FVector& Point) const;
    double DistanceTo(const FVector& Point) const;
    bool PlayerIsFree() const;
    void CompleteInteraction();
    bool Begin(AActor* A);
    /** Герой стоит спиной к точке взгляда: действие откладывается, пока он не повернётся. false — можно сразу. */
    bool Turns(FName Action, TFunction<void()> Go);
    void UpdateTurn(float Dt);
    /** Держит героя лицом к точке, пока идёт удержание. */
    void Face(FName Action, const FVector& Point) const;
    /** Панель открыта: объект на месте, виден, числа свежие. */
    void UpdateCard(float Dt);
    /** Точка взгляда, перенесённая вместе с объектом: лошадь переступает. */
    FVector CardPoint() const;
    void DoCard(FName Id);
    void SetState(EObolonInteractionState To);
    void Highlight(AActor* Object);
    UFUNCTION() void Hurt(float Value, float Max);

    FObolonCard Card;
    FVector CardAt = FVector::ZeroVector; // в осях объекта
    int32 CardRow = 0;
    float CardHeld = 0, CardHold = 0, CardShake = 0;
    double HurtAt = -100;
    bool bCard = false;

    TWeakObjectPtr<AActor> Focus;
    FObolonInteractionData Current;
    FVector FocusPoint = FVector::ZeroVector;
    EObolonInteractionState State = EObolonInteractionState::Idle;
    float Held = 0, SearchLeft = 0, LostFor = 0, Settle = 0, LastHealth = 0;
    bool bHeld = false, bBlocked = false, bCompleting = false;
    TFunction<void()> Turned;
    float TurnedFor = 0;
    bool bTurned = false; // действие дождалось поворота и идёт сейчас
    mutable int32 Traces = 0;
    int32 Switches = 0, Done = 0;
    /** Подсвеченные части и накладки, которые были на них раньше: возвращаются при потере фокуса. */
    TArray<TWeakObjectPtr<UMeshComponent>> Lit;
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> LitBefore;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> Glow;
};
