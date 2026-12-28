#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObolonDummy.h"
#include "ObolonInteriorTypes.h"
#include "ObolonWeaponInstance.h"
#include "ObolonWorldTypes.h"
#include "ObolonInteract.generated.h"

class AObolonCharacter;
class UArrowComponent;
class UAudioComponent;
class UBoxComponent;
class UPointLightComponent;
class USoundBase;
class UStaticMeshComponent;

/** Состояния объектов лежат в реестре строкой: запись структуры сохранения целиком, одно поле Values["State"]. */
namespace ObolonState
{
    template<class T> void Pack(const T& S, FObolonCellObjectState& To)
    {
        FString Text;
        T::StaticStruct()->ExportText(Text, &S, nullptr, nullptr, PPF_None, nullptr);
        To.Values.Add(TEXT("State"), Text);
    }
    template<class T> bool Unpack(const FObolonCellObjectState& From, T& S)
    {
        const FString* Text = From.Values.Find(TEXT("State"));
        return Text && T::StaticStruct()->ImportText(**Text, &S, nullptr, PPF_None, nullptr, TEXT("State"));
    }
    OBOLON_API USoundBase* Sound(const FString& Name);
    /** Звук в точке объекта: затухание и дальность — ATT_Small, высота тона слегка меняется от раза к разу. */
    OBOLON_API void Play(const AActor* At, const FString& Name, float Volume = 1);
    /** Команда объекту по постоянному ID: живому актору — сразу, выгруженному — в его состояние в реестре. */
    OBOLON_API bool Operate(const UObject* Context, FName ObjectId, bool bOn, AActor* User);
    /** Включено или открыто, в том числе у выгруженного объекта. */
    OBOLON_API bool IsOperated(const UObject* Context, FName ObjectId);
}

UINTERFACE(meta=(CannotImplementInterfaceInBlueprint))
class UObolonMechanism : public UInterface { GENERATED_BODY() };

/** То, чем управляют выключатели и генераторы: ворота, двери, лампы, вентиляторы, вывески. */
class OBOLON_API IObolonMechanism
{
    GENERATED_BODY()
public:
    /** Выключатель перевели. */
    virtual void Operate(bool bOn, AActor* User) {}
    /** Питание источника (параметр Power) появилось или пропало. */
    virtual void PowerChanged() {}
    // Объект может быть выгружен: тогда команда меняет только его запись. Обе функции вызываются и у CDO класса.
    virtual void OperateSaved(const FObolonCellObject& Object, FObolonCellObjectState& State, bool bOn) const {}
    virtual bool IsOperated(const FObolonCellObject& Object, const FObolonCellObjectState& State) const { return false; }
};

/** Строка окна: предмет, товар, срок отдыха. */
struct FObolonPanelRow
{
    FName Id;
    FText Name, Note;
    bool bEnabled = true;
    /** Для столбца с разделами: номер раздела, сколько ячеек занято и сколько штук. */
    int32 Group = 0, Cells = 1, Count = 0;
    /** Подпись внизу окна, пока строка выбрана. */
    FText Info;
    /** Короткая подпись в углу ячейки: цена. */
    FText Tag;
    /** Картинка в ячейке: модель вещи или вид оружия. */
    TSoftObjectPtr<UStaticMesh> Mesh;
    FObolonWeaponInstance Look;
};
/** Раздел столбца. Cells > 0 — сетка ячеек, 0 — вещи без ячеек (деньги, ключи), −1 — обычные строки. */
struct FObolonPanelGroup { FText Title, Note; int32 Cells = -1; };
/** Что показать в окне (ObolonInteractionUI.h). Окно о хранилищах и торговле ничего не знает. */
struct FObolonPanelPage { FText Title, Text, Foot, Verb, AllVerb; FText Heads[2]; TArray<FObolonPanelRow> Rows[2]; TArray<FObolonPanelGroup> Groups[2]; FText MoveVerb;
    /** Разделы над столбцами: выбираются мышью и клавишей MoveVerb. */
    TArray<FText> Tabs; int32 Tab = 0;
    /** Действия правого столбца, если они не те, что у левого. */
    FText OtherVerb, OtherAllVerb; };

UINTERFACE(meta=(CannotImplementInterfaceInBlueprint))
class UObolonPanelSource : public UInterface { GENERATED_BODY() };

class OBOLON_API IObolonPanelSource
{
    GENERATED_BODY()
public:
    virtual void FillPage(FObolonPanelPage& Page) const {}
    /** Выбрана строка. bAll — вся стопка. false — окно закрывается. */
    virtual bool Pick(int32 Column, FName Row, bool bAll, AActor* User) { return false; }
    /** Клавиша F: переложить в другое место. */
    virtual void Shift(int32 Column, FName Row, AActor* User) {}
    /** Выбран раздел над столбцами. */
    virtual void SetTab(int32 To) {}
    virtual void PanelClosed() {}
};

/**
 * Дверь: створка на петлях, двойная, раздвижная или рольставни. Tick включён только во время движения.
 * Точка актора — середина проёма на полу, X — наружу, створка перекрывает проём вдоль Y.
 * Params: Mesh, Kind (Swing, Double, Slide, SlideDouble, Shutter, Garage, Barrier), Width, Height, State, Key, Power, Entrance, Name, Sound, Swing (1, -1, 0 — от игрока), Angle, Speed, OneSide,
 *         Axis (высота оси шлагбаума), Shut (звук в конце закрывания), Hold (секунды удержания), Remote=1 (открывается только кнопкой или рычагом), Auto (секунды: сама открывается перед игроком и закрывается за ним).
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonDoor : public AActor, public IObolonUsable, public IObolonCellActor, public IObolonMechanism
{
    GENERATED_BODY()
public:
    AObolonDoor();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual EObolonPrompt GetPrompt(const AActor* User, FText& Name) const override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void RefuseInteraction(AActor* User) override;
    /** Запереть своим ключом. */
    virtual void InteractAlternate(AActor* User) override;
    virtual void GetHighlightParts(TArray<UMeshComponent*>& Parts) const override;
    virtual void Operate(bool bOn, AActor* User) override;
    virtual void OperateSaved(const FObolonCellObject& Object, FObolonCellObjectState& Saved, bool bOn) const override;
    virtual bool IsOperated(const FObolonCellObject& Object, const FObolonCellObjectState& Saved) const override;
    virtual void Tick(float Dt) override;
    virtual void BeginPlay() override;

    UFUNCTION(BlueprintPure, Category="Obolon") EObolonDoorState GetState() const { return State; }
    /** Где сейчас створки. */
    FBox GetLeafBounds() const;
    /** Середина проёма у пола и его ширина: створка может быть открыта. */
    FVector GetMiddle(float& OutWidth) const;
    /** Закрыта, но питания нет: не открыть, пока его не дадут. */
    UFUNCTION(BlueprintPure, Category="Obolon") bool LacksPower() const;
    /** Открывает, даже если дверь ведёт в помещение, которое ещё не готово: вызывает вход, когда всё загружено. */
    void OpenFor(const AActor* User);
    void Shut();
    /** Рядом взорвалось. Дверь с Blast=1 вышибает, даже запертую; это навсегда. */
    void Blasted(const FVector& At);
    /** Открывается только кнопкой или рычагом. */
    bool IsRemote() const { return bRemote; }
    FName GetId() const { return DoorID; }
    int32 GetPauses() const { return Pauses; }
    /** Насколько открыта: 0..1. */
    float GetAlpha() const { return Alpha; }

protected:
    /** Слово подсказки: «Открыть», у ворот «Открыть ворота». */
    virtual FText Verb(bool bOpen) const;

    void Pose();
    /** Створка относительно актора при доле открытия At. */
    FTransform LeafAt(int32 I, float At) const;
    bool Blocks(float At) const;
    UFUNCTION() void Approach(UPrimitiveComponent* Mine, AActor* Other, UPrimitiveComponent* Theirs, int32 Body, bool bSweep, const FHitResult& Hit);
    UFUNCTION() void Depart(UPrimitiveComponent* Mine, AActor* Other, UPrimitiveComponent* Theirs, int32 Body);
    void AutoShut();
    void SetState(EObolonDoorState To);
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Leaves;
    FName DoorID, Key, Power, Entrance;
    FString Kind, SoundName;
    FText Title;
    EObolonDoorState State = EObolonDoorState::Closed;
    float Width = 90, Height = 210, Angle = 95, Alpha = 0, Waited = 0, MeshZ = 1, Speed = 1.6f, Hold = 0, Auto = 0, Axis = 95;
    FString ShutName;
    int32 Side = 1, FixedSide = 0, Pauses = 0;
    bool bUnlocked = false, bOneSide = false, bTouched = false, bRemote = false, bBreaks = false;
    /** Насколько распахнута выбитая. */
    static constexpr float Torn = .82f;
    FTimerHandle AutoTimer;
};

/**
 * Ворота: распашные, раздвижные, гаражные, рольставни, шлагбаум, рыночные, промышленные. Это тяжёлая дверь со столбами или рамой:
 * удержание, своя рама (Params: Frame), створки останавливают и персонажа, и машину. Остальные параметры — как у двери.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonGate : public AObolonDoor
{
    GENERATED_BODY()
public:
    AObolonGate();
    virtual void Setup(const FObolonCellObject& Object) override;
protected:
    virtual FText Verb(bool bOpen) const override;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Frame;
};

/**
 * Вход в помещение. Помещения стоят на своих местах, поэтому обычно вход непрерывный: E просит загрузку и, когда пол, стены и коллизия готовы, открывает дверь (Door).
 * Лестницы на крышу и люки переносят игрока (Transfer): место проверяется капсулой, запасное — последний безопасный выход.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonInteriorEntrance : public AActor, public IObolonUsable, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonInteriorEntrance();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<USceneComponent> Root;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UBoxComponent> Trigger;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UArrowComponent> Arrow;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obolon") TObjectPtr<UStaticMeshComponent> Mesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName EntranceID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName BuildingID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName InteriorID;
    /** Парный вход: другая дверь этого помещения или верх лестницы. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName ExitID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") EObolonBuildingAccess AccessType = EObolonBuildingAccess::Full;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") float InteractionDistance = 220;
    /** Где игрок окажется внутри и снаружи: точка на полу и куда смотреть. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FTransform InteriorTransform;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FTransform ExteriorTransform;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bLocked = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bBlocked = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") bool bEnabled = true;
    /** Помещение отдельным уровнем. В городе не используется: все помещения собираются на месте (Docs/Interiors/InteriorStreaming.md). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TSoftObjectPtr<UWorld> InteriorLevel;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FText InteractionText;

    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual EObolonPrompt GetPrompt(const AActor* User, FText& Name) const override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    /** Начинает вход или выход. Door — дверь, которую открыть, когда помещение готово. false, если вход занят или закрыт. */
    bool TryUse(AObolonCharacter* Who, AObolonDoor* Door);
    bool IsBusy() const { return bBusy; }

private:
    void Check();
    void Finish(const FText& Message);
    UPROPERTY() TObjectPtr<AObolonCharacter> User;
    TWeakObjectPtr<AObolonDoor> Waiting;
    bool bBusy = false, bTransfer = false, bGoingOut = false, bFaded = false;
    double Until = 0;
    FName Key;
    EObolonPrompt Verb = EObolonPrompt::Enter;
    FTimerHandle Timer;
};

/** Шкаф, холодильник, ящик, сейф, багажник… Содержимое выбирается один раз по таблице и постоянному Seed. Params: Mesh, Lid, LidAt, LidTurn, LidMove, Table, Items, Key, State, Name, Cache, Sound, Hold (секунды обыска; без него — по размеру). */
UCLASS(NotPlaceable)
class OBOLON_API AObolonLootContainer : public AActor, public IObolonUsable, public IObolonCellActor, public IObolonPanelSource
{
    GENERATED_BODY()
public:
    AObolonLootContainer();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual EObolonPrompt GetPrompt(const AActor* User, FText& Name) const override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void RefuseInteraction(AActor* User) override;
    /** Окно «что взять». */
    virtual void InteractAlternate(AActor* User) override;
    virtual void FillPage(FObolonPanelPage& Page) const override;
    virtual bool Pick(int32 Column, FName Row, bool bAll, AActor* User) override;
    virtual void Tick(float Dt) override;

    EObolonContainerState GetState() const { return State; }
    const TMap<FName, int32>& GetItems() const { return Items; }
    FName GetId() const { return ContainerID; }
    /** Рядом взорвалось: у ящика с Blast=1 сорвало замок. */
    void Blasted(const FVector& At);

private:
    void Pose();
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Lid;
    FName ContainerID, Table, Key;
    TMap<FName, int32> Items, Fixed;
    FText Title;
    FString SoundName;
    FVector LidAt = FVector::ZeroVector, LidMove = FVector::ZeroVector;
    FRotator LidTurn = FRotator::ZeroRotator;
    EObolonContainerState State = EObolonContainerState::Closed;
    float Alpha = 0, Hold = 0;
    bool bUnlocked = false, bCache = false, bTouched = false, bBreaks = false;
};

/**
 * Выключатель, кнопка, рычаг, автомат, щит. Его ID — имя группы питания: от него горят лампы помещения и работает всё, у чего Power = этот ID.
 * Params: Mesh, Handle, HandleAt, HandleTurn (рукоятка), Type (Switch, Button, Lever, Breaker, Panel, DoorButton, GateButton, Emergency), On, Name, Needs (предмет, расходуется один раз),
 *         Power (ID источника: другой выключатель или генератор), Targets (ID через пробел: ворота, двери, лампы), Hold, Lamp=1 (лампочка на корпусе), Verb (что включаем: «освітлення»).
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonSwitch : public AActor, public IObolonUsable, public IObolonCellActor, public IObolonMechanism
{
    GENERATED_BODY()
public:
    AObolonSwitch();
    bool IsOn() const { return bOn; }
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void PowerChanged() override { Show(); }
    virtual void GetHighlightParts(TArray<UMeshComponent*>& Parts) const override;
    virtual void Tick(float Dt) override;
    virtual void BeginPlay() override;
private:
    void Show();
    bool HasSource() const;
    /** Кнопка не имеет своего положения: она показывает, открыта ли её цель. */
    bool IsButton() const { return Type.EndsWith(TEXT("Button")); }
    bool IsActive() const;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Handle;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Lamp;
    FName SwitchID, Needs, Power;
    FString Type;
    TArray<FName> Targets;
    FText Title, What;
    FRotator HandleTurn = FRotator::ZeroRotator;
    float Hold = -1, At = 0;
    bool bOn = false, bTouched = false, bLamp = false;
};

/** Генератор: источник питания для выключателей и механизмов с Power = его ID. Params: Mesh, State, Name, Fuel (предмет для заправки), Repair (предмет для починки), Hold. */
UCLASS(NotPlaceable)
class OBOLON_API AObolonGenerator : public AActor, public IObolonUsable, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonGenerator();
    EObolonGeneratorState GetState() const { return State; }
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void BeginPlay() override;
private:
    void SetState(EObolonGeneratorState To);
    void Show();
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Lamp;
    UPROPERTY() TObjectPtr<UPointLightComponent> Light;
    UPROPERTY() TObjectPtr<UAudioComponent> Hum;
    FName GeneratorID, Fuel, Repair;
    FText Title;
    EObolonGeneratorState State = EObolonGeneratorState::Off;
    float Hold = 0;
    bool bTouched = false;
    FTimerHandle Timer;
};

/**
 * Лампа, вентилятор, вывеска, сирена, радио: работает, когда включено и есть питание. Params: Mesh, Part, PartAt, Spin (градусов в секунду), Light (сила), Color (hex), Radius, LightAt, Sound (имя петли),
 * Power (источник), On, Use=1 (включается сама кнопкой E), Name.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonDevice : public AActor, public IObolonUsable, public IObolonCellActor, public IObolonMechanism
{
    GENERATED_BODY()
public:
    AObolonDevice();
    bool IsOn() const { return bOn; }
    /** Включено и под напряжением. */
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsWorking() const;
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void Operate(bool bInOn, AActor* User) override;
    virtual void OperateSaved(const FObolonCellObject& Object, FObolonCellObjectState& Saved, bool bOn) const override;
    virtual bool IsOperated(const FObolonCellObject& Object, const FObolonCellObjectState& Saved) const override;
    virtual void PowerChanged() override { Show(); }
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
private:
    void Show();
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Part;
    UPROPERTY() TObjectPtr<UPointLightComponent> Light;
    UPROPERTY() TObjectPtr<UAudioComponent> Hum;
    FName DeviceID, Power;
    FString SoundName;
    FText Title;
    /** Воет: шум, который слышит охрана, пока устройство работает (сигнализация). */
    FTimerHandle Howl;
    float Spin = 0, Turn = 0, Rate = 0, Noise = 0, Bright = 0;
    /** bFlame — огонь: Part — пламя, гаснет вместе со светом, свет дрожит. */
    bool bOn = false, bUse = false, bTouched = false, bGlow = false, bFlame = false;
};

/**
 * То, что стоит непрочно: ведро на краю, труба у стены. Толкнул или попал пулей — падает с грохотом, и это слышит охрана.
 * Params: Mesh, Name, Verb, Sound (TinCan), Noise (60), Fall «x y z» и Turn «p y r» — куда и как ложится относительно места, см и градусы.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonLoose : public AActor, public IObolonUsable, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonLoose();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* By, AActor* Causer) override;
    virtual void Tick(float Dt) override;
    bool HasFallen() const { return bDown; }
private:
    void Push();
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    FTransform Stands, Lies;
    FName LooseID;
    FText Title, Verb;
    FString SoundName;
    float Noise = 60, Time = 0;
    bool bDown = false;
};

/** Торговая точка: пробное окно с ассортиментом. Настоящая торговля подключится через Shop (будущий ассет магазина). Params: Mesh, Name, ShopType, Items, Closed=1, Shop, Size. */
UCLASS(NotPlaceable)
class OBOLON_API AObolonTradePoint : public AActor, public IObolonUsable, public IObolonCellActor, public IObolonPanelSource
{
    GENERATED_BODY()
public:
    AObolonTradePoint();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void FillPage(FObolonPanelPage& Page) const override;
    virtual bool Pick(int32 Column, FName Row, bool bAll, AActor* User) override;
    /** Купить за талоны: деньги и товар меняются вместе или никак. */
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Buy(FName Item);
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsAvailable() const { return bAvailable; }
    const TMap<FName, int32>& GetStock() const { return Stock; }
    /** Ссылка на будущую систему торговли; пока не используется. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") TSoftObjectPtr<UDataAsset> Shop;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Obolon") FName ShopType;
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    FName PointID, After;
    FText Title;
    TMap<FName, int32> Stock;
    bool bAvailable = true, bTouched = false;
};

/** Постоянное хранилище. Предмет переходит между сумкой и хранилищем за одно действие: ровно столько, сколько принято. Params: Mesh, Lid, LidAt, LidTurn, LidMove, Name, Items, Slots, Sound. */
UCLASS(NotPlaceable)
class OBOLON_API AObolonStorage : public AActor, public IObolonUsable, public IObolonCellActor, public IObolonPanelSource
{
    GENERATED_BODY()
public:
    AObolonStorage();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void FillPage(FObolonPanelPage& Page) const override;
    virtual bool Pick(int32 Column, FName Row, bool bAll, AActor* User) override;
    virtual void PanelClosed() override { SetOpen(false); }
    /** Сколько перенесено. */
    UFUNCTION(BlueprintCallable, Category="Obolon") int32 Put(FName Item, int32 Count);
    UFUNCTION(BlueprintCallable, Category="Obolon") int32 Take(FName Item, int32 Count);
    const TMap<FName, int32>& GetItems() const { return Items; }
private:
    void SetOpen(bool bOpen);
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Lid;
    /** After — зона охраны: пока она не зачищена, место чужое. */
    FName StorageID, After;
    FText Title;
    FString SoundName;
    FVector LidAt = FVector::ZeroVector, LidMove = FVector::ZeroVector;
    FRotator LidTurn = FRotator::ZeroRotator;
    TMap<FName, int32> Items;
    int32 Slots = 40;
    /** Ящик для патронов: вместо вещей — запас патронов по типам. */
    bool bAmmo = false;
    bool bTouched = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FObolonRested, AActor*, User, float, Hours);

/** Место отдыха: меню «сколько отдыхать», потом экран гаснет, здоровье и силы восстанавливаются, часы города идут вперёд. Params: Mesh, Name, Heal (здоровья за час), Safe, Hold. */
UCLASS(NotPlaceable)
class OBOLON_API AObolonRestPoint : public AActor, public IObolonUsable, public IObolonCellActor, public IObolonPanelSource
{
    GENERATED_BODY()
public:
    AObolonRestPoint();
    /** Для будущих систем: усталость, безопасность места, сохранение. */
    UPROPERTY(BlueprintAssignable, Category="Obolon") FObolonRested OnRested;
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void FillPage(FObolonPanelPage& Page) const override;
    virtual bool Pick(int32 Column, FName Row, bool bAll, AActor* User) override;
    UFUNCTION(BlueprintCallable, Category="Obolon") bool Rest(AActor* User, float Hours);
    UFUNCTION(BlueprintPure, Category="Obolon") bool IsSafe() const { return bSafe; }
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    void Wake();
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    TWeakObjectPtr<AObolonCharacter> Sleeper;
    FName PointID, After;
    FText Title;
    float Heal = 12, Hold = 1, Asleep = 0;
    bool bSafe = true;
    FTimerHandle Timer;
};

/** Предмет обстановки, который можно прочитать, осмотреть или попробовать: объявление, схема, часы, автомат. Params: Mesh, Name, Type (Read, Inspect, Use), Text (строки через |), Sound, Found=1 (засчитать находкой). */
UCLASS(NotPlaceable)
class OBOLON_API AObolonNotice : public AActor, public IObolonUsable, public IObolonCellActor, public IObolonPanelSource
{
    GENERATED_BODY()
public:
    AObolonNotice();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void FillPage(FObolonPanelPage& Page) const override;
    bool WasRead() const { return bRead; }
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    FName NoticeID;
    FString Type, SoundName;
    FText Title, Text, Act;
    bool bRead = false, bFound = false;
};

UINTERFACE(meta=(CannotImplementInterfaceInBlueprint))
class UObolonVehicle : public UInterface { GENERATED_BODY() };

/** Транспорт: машина сейчас, самокат, велосипед и лошадь потом. Садятся через IObolonUsable, остальное одинаково для всех. */
class OBOLON_API IObolonVehicle
{
    GENERATED_BODY()
public:
    virtual bool CanEnterVehicle(const AObolonCharacter* Who, FText& Why) const = 0;
    virtual bool EnterVehicle(AObolonCharacter* Who) = 0;
    virtual bool CanExitVehicle(FText& Why) const = 0;
    virtual bool ExitVehicle() = 0;
    /** Где окажутся ступни водителя. false — выйти некуда. */
    virtual bool GetExitTransform(FTransform& Out) const = 0;
};
