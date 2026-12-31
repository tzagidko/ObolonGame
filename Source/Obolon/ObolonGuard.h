#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/Decorators/BTDecorator_BlackboardBase.h"
#include "BehaviorTree/Tasks/BTTask_MoveTo.h"
#include "Navigation/PathFollowingComponent.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonInteract.h"
#include "ObolonRider.h"
#include "ObolonStealth.h"
#include "ObolonGuard.generated.h"

class AObolonGuard;
class AObolonGuardBrain;
class AObolonGuardZone;
class UBehaviorTree;
class UObolonInventory;
class UStaticMeshComponent;

/**
 * Охрана территории. У склада — нейтральная: на улице прохожего не трогает, на своей земле просит уйти, стреляет, только если на неё напали,
 * в неё целятся или гость не ушёл. У аванпоста — враждебная: у забора требует уйти, но не стреляет, за забором нападает сразу.
 * Разница — в настройках зоны (Band, Patience, Side), а не в коде охранника.
 *
 * Что видит и слышит — AI Perception (зрение, слух). Что делает — дерево поведения и доска (Blackboard). Как идёт — система путей движка
 * по сетке зоны. Где игрок сейчас, охранник не знает: он помнит последнее место, где его видел или слышал, и проверяет его.
 * В бою: укрытия, смена места, очередь на стрельбу, граната, отход и бинт — ObolonGuardTactics.cpp.
 * Описание: Docs/AI/Stealth.md, Docs/AI/Perception.md, Docs/AI/Tactics.md.
 */
UENUM()
enum class EObolonGuardMode : uint8 { Patrol, Curious, Search, Warn, Fight, Evade };

/** Кто он в группе: от роли зависит, на каком расстоянии он держится и что делает в бою. */
UENUM()
enum class EObolonGuardRole : uint8 { Sentry, Fighter, Stormer, Marksman, Marauder, Boss };

/** Повод подать голос. Текст идёт субтитром, запись — из набора голоса, когда она есть. */
UENUM()
enum class EObolonCall : uint8 { Notice, Demand, Spotted, CallAll, Lost, Calm, Hurt, Death, Grenade, Reload, Flank, Order };

/** Сетка, по которой ходит охрана зоны. Заполняется от точек обхода лучами, понемногу за кадр: загрузку города она не задерживает. */
/** Сколько игрового потока стоят люди: тело и его тик (Body), поза, оружие в руках и на теле (Pose), мысли и стрельба (Mind). Секунды, копятся; для проверок. Полную цену вместе с движком даёт Tools\Shots.ps1: столбец game_ms с людьми и с ключом -ObolonNoGuards. */
struct FObolonGuardCost
{
    static inline double Body = 0, Pose = 0, Mind = 0;
    double& To;
    const double From = FPlatformTime::Seconds();
    explicit FObolonGuardCost(double& In) : To(In) {}
    ~FObolonGuardCost() { To += FPlatformTime::Seconds() - From; }
};

class FObolonWalkGrid
{
public:
    static constexpr float Cell = 30, Radius = 27, Half = 86, Climb = 45;
    /** Core — что нужно сразу. Остальное (улица вокруг, куда охрана выходит в погоне) достраивается потом, когда сетка уже работает. */
    void Start(UWorld* World, const FBox& Bounds, const TArray<FVector>& Seeds, const FBox& Core = FBox(ForceInit));
    /** true — готово: по сетке можно ходить. */
    bool Step(double Seconds);
    bool IsReady() const { return bReady; }
    /** Достроено и всё вокруг. */
    bool IsWhole() const { return bReady && Head >= Queue.Num(); }
    int32 Num() const { return Nodes.Num(); }
    /** Ближайшее место, где можно стоять. */
    int32 Find(const FVector& P, float Reach, float Up = 110) const;
    FVector At(int32 Node) const { return FVector(Nodes[Node].P); }
    /** Перелезть через низкое: место перед преградой, её верх и место за ней. */
    struct FHop { FVector From, Top, To; };
    /** Не вышло перелезть: больше здесь не пробует. */
    void Ban(const FVector& From);
    int32 CountHops() const { return Hops.Num(); }
    /** Путь ногами. Over — можно и перелезать: сюда попадут места, где это нужно. bPartial — если до цели не дойти, до ближайшего к ней места. */
    bool FindPath(const FVector& From, const FVector& To, TArray<FVector>& Out, bool bPartial = true, TArray<FHop>* Over = nullptr);
    /** Случайное место рядом, до которого можно дойти. */
    bool Around(const FVector& P, float Near, float Far, FVector& Out) const;
    /**
     * Место у укрытия, найденное вместе с сеткой. За низким (мешки, капот) приседают и поднимаются выстрелить, из-за высокого (угол, контейнер)
     * выходят на соседнее место Peek. Way — с какой стороны оно закрывает.
     */
    struct FCover { FVector3f At, Peek; FVector2f Way; bool bLow = false; };
    const TArray<FCover>& GetCovers() const { return Covers; }
    /** Двери, которые охрана открывает сама: в сетке их нет, на пути их открывают. */
    const TArray<TWeakObjectPtr<AObolonDoor>>& GetDoors() const { return Doors; }
    static bool CanPass(const AObolonDoor& Door);
    /** Все точки и связи в файл: по строке на точку. Для поиска разрывов, см. -DumpGrid в проверке Outposts. */
    void Dump(const FString& File) const;

private:
    struct FNode { FVector3f P; int32 Next[8]; bool Has(int32 J) const { for (const int32 N : Next) if (N == J) return true; return false; } };
    void Expand(int32 I);
    void FindCover(int32 I);
    /** Преграда по пояс: есть ли на ней место для ног и куда за ней спрыгнуть. */
    void FindHop(int32 I, int32 K);
    void LinkHops();
    int32 Add(const FVector& P);
    int32 InColumn(const FIntPoint& C, double Z, double Within) const;
    bool Probe(double X, double Y, double Z, FVector& Out, double Dx = 0, double Dy = 0) const;
    /** То же, но у двери точка может сдвинуться внутри своей клетки: в проёме человеку остаётся сантиметров тридцать, и мимо середины шаг сетки промахивается. */
    bool ProbeNear(double X, double Y, double Z, FVector& Out) const;
    /** Проёмы дверей: середина и направление поперёк прохода. */
    struct FThroat { FVector Middle, Side; };
    TArray<FThroat> Throats;
    bool IsStraight(int32 A, int32 B) const;
    /** Где сейчас стоят открытые створки: сетка строилась без них. Пройти там можно, но в обход лучше. */
    void LookAtLeaves();
    TSet<int32> Swung;
    TArray<uint8> LeafWas;
    int32 LeafOf = 0; // сколько было точек, когда на створки смотрели
    static FIntPoint ColumnOf(const FVector& P) { return FIntPoint(FMath::RoundToInt(P.X / Cell), FMath::RoundToInt(P.Y / Cell)); }
    TArray<FNode> Nodes;
    TMultiMap<FIntPoint, int32> Columns;
    TArray<TWeakObjectPtr<AObolonDoor>> Doors;
    TArray<TWeakObjectPtr<AActor>> Ignored;
    TWeakObjectPtr<UWorld> World;
    FBox Box = FBox(ForceInit), Inner = FBox(ForceInit);
    TArray<FCover> Covers;
    struct FLink { int32 To = INDEX_NONE; FVector3f Top; };
    TMap<int32, FLink> Hops;
    struct FHopWait { int32 I, K; FVector3f Top; };
    TArray<FHopWait> Waiting;
    /** Очередь узлов, от которых сетка растёт дальше: сначала внутри Inner, потом всё остальное. */
    TArray<int32> Queue, Later;
    int32 Head = 0;
    bool bReady = false;
    // Поиск: массивы живут между запросами.
    TArray<float> Cost;
    TArray<int32> Back;
    TArray<uint32> Seen;
    uint32 Stamp = 0;
};

/**
 * Охраняемая территория: где ходит охрана и куда посторонним нельзя.
 * Params: Area и Keep «x0 y0 x1 y1» в метрах (Keep — несколько через «;»), Low, High — высоты зоны, м; Interior — помещение внутри; Name.
 * Band — ширина полосы предупреждения вокруг Keep, м; Patience — сколько секунд терпят внутри (0 — нападают сразу); Chase — докуда преследуют, м;
 * Side — сторона: есть она — это аванпост, а не нейтральная охрана.
 *
 * Зона же держит группу вместе: очередь на стрельбу, гранаты, кто заходит сбоку, занятые укрытия, тревогу и память о нападении.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonGuardZone : public AActor, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonGuardZone();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void Tick(float Dt) override;
    static AObolonGuardZone* Find(const UObject* Context, FName Id);
    /** Охрана есть в игре: -ObolonNoGuards и Obolon.Guards 0 её убирают. */
    static bool IsEnabled();
    void Join(AObolonGuard* Guard) { Guards.AddUnique(Guard); }
    const TArray<TWeakObjectPtr<AObolonGuard>>& GetGuards() const { return Guards; }
    /** Чужим сюда нельзя. */
    bool Keeps(const FVector& P) const;
    /** Сколько до охраняемого места, см. Внутри — 0. */
    float Off(const FVector& P) const;
    bool IsReady() const { return Grid.IsReady(); }
    /** Сетка построена по тому, что стоит сейчас: дом загружен, двери те же. */
    bool IsFresh() const { return Grid.IsReady() && !bBuilding && Signed == Sign(); }
    FObolonWalkGrid& GetGrid() { return Grid; }
    int32 GetBuilds() const { return Builds; }
    FName GetId() const { return ZoneID; }

    /** Полоса у забора, где требуют уйти, см. 0 — снаружи не трогают. */
    float GetBand() const { return Band; }
    float GetPatience() const { return Patience; }
    float GetChase() const { return Chase; }
    bool IsOutpost() const { return !Side.IsNone(); }
    FName GetSide() const { return Side; }
    /** С какого расстояния охрана просыпается, см: поднятая по тревоге — издалека. */
    float GetWakeRange() const { return Roused > 0 ? 24000.f : 9500.f; }

    // ---- Группа. Маркер стрельбы берут на несколько секунд: бьют двое-трое, остальные в это время меняют место.
    bool TakeShot(const AObolonGuard* Who);
    void GiveShot(const AObolonGuard* Who);
    int32 CountShooters() const { return Shooters.Num(); }
    /** Одна граната на группу раз в 15–20 секунд. */
    bool TakeThrow();
    /** Заходит сбоку один, и не чаще раза в несколько секунд. */
    bool TakeFlank(const AObolonGuard* Who);
    /** Занять место, чтобы двое не бежали в одно укрытие. */
    void SetPost(const AObolonGuard* Who, const FVector& At);
    bool IsTaken(const AObolonGuard* Who, const FVector& At) const;
    /** Сколько наших сейчас в бою и где их середина. */
    int32 CountFight(FVector* Middle = nullptr) const;
    int32 CountAlive() const;
    /** На аванпост нападали: до утра обидчика встречают огнём. */
    void Resent();
    bool IsResentful() const { return Grudge > 0; }
    /** Тревога: дальние просыпаются, резерв выходит. */
    void Rouse(float Seconds = 60);
    bool IsRoused() const { return Roused > 0; }
    /** Живой охраны не осталось. Само место после этого пустым и остаётся. */
    bool IsCleared() const { return bCleared; }
    /** Зона с этим ID зачищена, даже если её ячейка сейчас выгружена. Пустой ID — место ничьё, то есть свободно. */
    static bool IsFree(const UObject* Context, FName ZoneId);
    DECLARE_MULTICAST_DELEGATE_OneParam(FCleared, AObolonGuardZone*);
    static FCleared OnCleared;
    /** Сколько раз менялись посты. */
    int32 GetShifts() const { return Shifts; }
    void TickGroup(float Dt);
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;

private:
    uint32 Sign() const;
    FObolonWalkGrid Grid, Next;
    TArray<TWeakObjectPtr<AObolonGuard>> Guards;
    TArray<FBox2D> Keep;
    FBox Area = FBox(ForceInit);
    FName ZoneID, Interior;
    uint32 Signed = 0;
    float Wait = 0;
    int32 Builds = 0;
    bool bBuilding = false;

    struct FShooter { TWeakObjectPtr<const AObolonGuard> Who; double Since = 0, Seen = 0; };
    TArray<FShooter> Shooters;
    TMap<TWeakObjectPtr<const AObolonGuard>, double> Resting;
    TMap<TWeakObjectPtr<const AObolonGuard>, FVector> Posts;
    TWeakObjectPtr<const AObolonGuard> Flanker;
    double AskedShot = -10, NextThrow = 0, FlankedAt = -100;
    FName Side;
    /** Grudge — часов до утра, Roused — секунд тревоги. */
    float Band = 0, Patience = 7, Chase = 4000, Grudge = 0, Roused = 0, HourWas = -1, ShiftIn = 90;
    int32 Shifts = 0;
    bool bCleared = false;
};

USTRUCT()
struct FObolonZoneSaveState
{
    GENERATED_BODY()
    UPROPERTY() float Grudge = 0;
    UPROPERTY() bool bCleared = false;
};

USTRUCT()
struct FObolonGuardSaveState
{
    GENERATED_BODY()
    UPROPERTY() FName GuardID;
    UPROPERTY() bool bDead = false;
    UPROPERTY() float Health = 100;
    UPROPERTY() FVector Feet = FVector::ZeroVector;
    UPROPERTY() float Yaw = 0;
    /** Обыскивали: что осталось, потому что не поместилось. */
    UPROPERTY() bool bRolled = false;
    UPROPERTY() TMap<FName, int32> Loot;
};

/**
 * Охранник: тот же персонаж, что и игрок, — та же модель, тот же урон, броня и оружие, — но ведёт его AObolonGuardBrain.
 * Params: Zone, Route «x y z пауза дело взгляд сиденье;…» (м, с; дело — sit, sleep, warm, smoke; взгляд — градусы, сиденье — см), Weapon, Gear «VestHomemade Mask», Name, Start — номер первой точки.
 * Npc — описание DA_NPC_*: внешность, оружие, вещи, роль (UObolonNpc); то, что записано в самих Params, важнее. Look «голова комплект» — номера в списках.
 * Role — Sentry, Fighter, Stormer, Marksman, Marauder, Boss; Grenades, Heals — сколько гранат и аптечек; Hold 1 — не уходит с поста (вышка, крыша);
 * Reserve 1 — появляется только по тревоге.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonGuard : public AObolonCharacter, public IObolonCellActor, public IObolonUsable
{
    GENERATED_BODY()
public:
    AObolonGuard();
    virtual void Setup(const FObolonCellObject& Object) override;
    /** Обыскать тело: таблица лута типа (UObolonNpc::Loot), горсть патронов к его оружию и Params: Items. */
    virtual void GetInteractionData(const AActor* User, FObolonInteractionData& Data) const override;
    virtual void OnUsed_Implementation(AActor* User) override;
    virtual void GetHighlightParts(TArray<UMeshComponent*>& Parts) const override {}
    virtual bool HasCard() const override; // убитого обыскивают, живой ПКМ не занимает
    const TMap<FName, int32>& GetLoot() const { return Loot; }
    bool IsSearched() const { return bRolled && Loot.IsEmpty(); }
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual bool NeedsRespawn(const FObolonCellObjectState& State) const override;
    virtual void GetLookRay(FVector& From, FVector& Dir) const override;
    virtual void GetActorEyesViewPoint(FVector& Location, FRotator& Rotation) const override;
    virtual UAISense_Sight::EVisibilityResult CanBeSeenFrom(const FCanBeSeenFromContext& Context, FVector& OutSeenLocation, int32& OutNumberOfLoSChecksPerformed, int32& OutNumberOfAsyncLosCheckRequested, float& OutSightStrength, int32* UserData = nullptr, const FOnPendingVisibilityQueryProcessedDelegate* Delegate = nullptr) override;
    virtual void FellOutOfWorld(const UDamageType& Type) override;

    /** Остановка: где, сколько стоит, чем занят (Rest, Seat — высота сиденья, см), куда смотрит, градусы; Yaw < −360 — всё равно. */
    struct FStop { FVector At; float Wait = 2; ObolonRider::ERest Rest = ObolonRider::ERest::None; float Yaw = -1000, Seat = 0; };
    const TArray<FStop>& GetRoute() const { return Route; }
    AObolonGuardBrain* GetBrain() const;
    AObolonGuardZone* GetZone() const { return Zone.Get(); }
    /** Загрузка сохранения ставит место заново, а нетронутого охранника оставляет: он находит новое. */
    AObolonGuardZone* FindZone();
    FName GetId() const { return GuardID; }
    bool IsDead() const { return bDying; }
    bool IsAwake() const { return bAwake; }
    /** Земля под ногами есть, игрок рядом: можно ходить. */
    void Wake(bool bOn);
    /** Далеко, но видно (бинокль, оптика): стоит на посту с редкой позой, не думает и не ходит, а пулю получает. */
    void Appear(bool bOn);
    bool IsShown() const { return bShown; }
    EObolonGuardRole GetRole() const { return Role; }
    bool HoldsPost() const { return bHolds; }
    bool IsReserve() const { return bReserve; }
    const FText& GetTitle() const { return Title; }
    const class UObolonNpc* GetNpc() const { return Npc; }
    /** Доля обычной скорости: у каждого типа своя походка. */
    float GetPace() const;
    int32 Grenades = 0, Heals = 0;
    /** Загрузка игры: забыть всё и вернуться на пост. */
    void Recall();
    /** Взрыв сбил с ног: лежит, потом встаёт. В это время не думает и не стреляет. */
    void KnockDown(const FVector& Way);
    bool IsDown() const { return Down != EDown::No; }
    /** Жест рукой: «туда», «стой», «ко мне». */
    void Signal(ObolonRider::ESign Sign, const FVector& To, float Seconds = 1.4f);
    /** Чем занят на остановке. */
    void Rest(ObolonRider::ERest Kind, float Seat);
    ObolonRider::ERest GetRest() const { return Resting; }
    /** Ещё сидит, лежит или встаёт: идти рано. */
    bool IsSettled() const { return Resting != ObolonRider::ERest::None || RestPart > .02f; }
    /** Поменяться постами: оба пойдут новыми путями. */
    void Swap(AObolonGuard& With);
    int32 GetFalls() const { return Falls; }
    /** Куда целится: точка и ошибка наводки. */
    FVector AimAt = FVector::ZeroVector;
    bool bAims = false;
    int32 First = 0;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Die() override;
    virtual void AfterDeath() override;
    virtual void Tick(float Dt) override;
    virtual bool PoseBody(FObolonRiderPose& P) override;
    virtual TSoftObjectPtr<USkeletalMesh> GetModel() const override;

public:
    /** Чьим голосом говорит. Пусто — записи ещё нет, остаётся субтитр. */
    const class UObolonVoice* GetVoice() const;

private:
    enum class EDown : uint8 { No, Lies, Rises };
    void GetUp();
    UFUNCTION() void Hurt(const FObolonDamageReport& Report);
    UObolonInventory* Bag() const;
    TArray<FStop> Route;
    TArray<FName> Gear;
    TWeakObjectPtr<AObolonGuardZone> Zone;
    FName GuardID, ZoneID, WeaponID;
    /** Карманы: точка, за которую берётся обыск. Включается после смерти и лежит у таза. */
    UPROPERTY() TObjectPtr<class USphereComponent> Pockets;
    void Rummage();
    TMap<FName, int32> Loot;
    FString Stock;
    bool bRolled = false;
    UPROPERTY(Transient) TObjectPtr<const class UObolonNpc> Npc;
    /** Которая из голов и который из комплектов. */
    int32 HeadPick = 0, WearPick = 0;
    void Dress();
    FVector Fallen = FVector::ZeroVector;
    FText Title;
    EObolonGuardRole Role = EObolonGuardRole::Sentry;
    bool bAwake = false, bShown = false, bStood = false, bWasDead = false, bHurt = false, bHolds = false, bReserve = false;
    float Left = 100;
    EDown Down = EDown::No;
    float DownFor = 0, DownYaw = 0;
    bool bProne = false;
    int32 Falls = 0;
    ObolonRider::ESign Sign = ObolonRider::ESign::There;
    FVector SignTo = FVector::ZeroVector;
    double SignAt = -100;
    float SignLong = 1;
    ObolonRider::ERest Resting = ObolonRider::ERest::None, RestWas = ObolonRider::ERest::None;
    float RestPart = 0, RestSeat = 0;
    double RestAt = 0;
    /** Раненая нога: 0 — левая, 1 — правая, −1 — цел. */
    int32 Lame = -1;
};

/** Ведёт по пути. От движкового отличается одним: дошёл ли — сверяет с концом пути. */
UCLASS()
class UObolonGuardFeet : public UPathFollowingComponent
{
    GENERATED_BODY()
public:
    UObolonGuardFeet();
    /** Тот же поход другой дорогой: задание не прерывается. */
    void Renew(const TArray<FVector>& Points);
};

/** Голова охранника: восприятие, память, решения. Дерево поведения выбирает по доске, что делать, и вызывает Begin и Run. */
UCLASS()
class OBOLON_API AObolonGuardBrain : public AAIController
{
    GENERATED_BODY()
public:
    AObolonGuardBrain(const FObjectInitializer& Init);
    virtual void Tick(float Dt) override;
    virtual void OnPossess(APawn* Who) override;
    virtual void OnUnPossess() override;
    virtual void UpdateControlRotation(float Dt, bool bUpdatePawn) override;
    virtual void FindPathForMoveRequest(const FAIMoveRequest& Move, FPathFindingQuery& Query, FNavPathSharedPtr& OutPath) const override;

    /** Угол зрения в сторону, градусы, и дальность, см. */
    UPROPERTY(EditAnywhere, Category="Obolon") float SightAngle = 62;
    UPROPERTY(EditAnywhere, Category="Obolon") float SightRange = 3800;
    UPROPERTY(EditAnywhere, Category="Obolon") float SearchTime = 26;
    /** Доля урона его оружия: один охранник не должен убивать за секунду. */
    UPROPERTY(EditAnywhere, Category="Obolon") float DamageScale = .24f;
    /** Ошибка наводки, градусы: когда только увидел, когда уже пристрелялся, и за сколько секунд. */
    UPROPERTY(EditAnywhere, Category="Obolon") float MissFirst = 5;
    UPROPERTY(EditAnywhere, Category="Obolon") float MissBest = 2;
    UPROPERTY(EditAnywhere, Category="Obolon") float MissTime = 5;
    /** Ближе этого за укрытием не прячутся: дерутся на месте, см. Отпускают на половину дальше. */
    UPROPERTY(EditAnywhere, Category="Obolon") float CloseRange = 420;

    EObolonGuardMode GetMode() const { return Mode; }
    float GetAwareness() const { return Awareness; }
    bool IsHostile() const { return bHostile; }
    bool Sees() const { return bSees; }
    /** Последнее известное место игрока или шума. */
    FVector GetInterest() const { return Interest; }
    int32 GetNoises() const { return Noises; }
    int32 GetStops() const { return Stops; }
    /** Чем занят в бою. */
    enum class EPlay : uint8 { Open, Go, Hide, Peek, Heal, Toss, Close };
    EPlay GetPlay() const { return Play.Step; }
    /** Сколько раз за жизнь занял укрытие, сменил место, бросил гранату, перевязался: для проверок. */
    struct FDeeds { int32 Covers = 0, Moves = 0, Throws = 0, Heals = 0, Flanks = 0, Hops = 0, Rolls = 0, Butts = 0; };
    const FDeeds& GetDeeds() const { return Deeds; }
    EObolonAlert GetAlert() const;
    void Hear(const FVector& At, float Loudness, FName Tag, AActor* By);
    void Struck(const FObolonDamageReport& Report);
    void Quit();
    void Reset();
    /** Сбит с ног и снова встал: Yaw — куда теперь обращён. */
    void Pause(bool bOn, float Yaw = 0);
    /** Поменялся постом: дальше идёт с ближайшей точки нового пути. */
    void NewRoute();

    // ---- Вызывает дерево поведения. Seconds — сколько действие уже идёт. true — закончено.
    enum class EAct : uint8 { NextStop, Pause, Turn, GoSee, LookAround, NextPlace, Warn, Fight, Follow, Hide };
    void Begin(EAct Act);
    bool Run(EAct Act, float Dt, float Seconds);
    void End(EAct Act);

private:
    UFUNCTION() void Perceived(AActor* Actor, FAIStimulus Stimulus);
    void Think(float Dt);
    void Look(float Dt, AObolonCharacter* Player);
    void FindBodies();
    void OpenDoors();
    void Dismiss();
    void SetMode(EObolonGuardMode To);
    void SetGoal(const FVector& At);
    FVector Post(int32 Next) const;
    /** Подать голос: Set — имя набора реплик из ObolonVoice.cpp. */
    void Say(const TCHAR* Set);
    /** Рука показывает то же, что голос. */
    void Sign(EObolonCall Call);
    void Shout();
    /** Увидел чужого: напасть или потребовать уйти. */
    void Challenge(const AObolonCharacter& Player);
    bool IsThreat(const AObolonCharacter& Player) const;
    void Attack(const TCHAR* Phrase);

    // ---- Бой: ObolonGuardTactics.cpp
    /** Одно движение в бою. true — цели давно не видно, пора идти её искать. */
    bool Battle(float Dt);
    void SetPlay(EPlay To, float Long = 0);
    /** Выбрать укрытие. bAway — подальше от врага. */
    bool PickSpot(bool bAway);
    /** Встать там, откуда видно, если укрыться негде. */
    bool PickOpen();
    bool Toss();
    /** Можно ли сейчас стрелять: выглянул, и очередь его. */
    bool MayShoot();
    float WantRange() const;
    /** Без ствола в руках: такого не боятся. */
    static bool IsBare(const AObolonCharacter& Player);
    /** Он вплотную и на том же этаже: прятаться поздно. */
    bool Brawl(float Dt, const AObolonCharacter& Player);
    const AObolonCharacter* Enemy() const;
    /** Насколько этот человек подозрителен: 0 — прохожий. Cap — выше этой уверенности он не поднимет. */
    float Suspect(const AObolonCharacter& Player, float& Cap) const;
    void Shoot(float Dt);
    /** На линии огня до этой точки стоит кто-то из своих. */
    bool IsFriendAhead(const FVector& To) const;
    float Blocked = 0; // сколько подряд
    static UBehaviorTree* GetTree();

    UPROPERTY(Transient) TObjectPtr<AObolonGuard> Me;
    TWeakObjectPtr<AObolonDoor> Opened;
    TSet<TWeakObjectPtr<const AActor>> Known;
    EObolonGuardMode Mode = EObolonGuardMode::Patrol;
    FVector Interest = FVector::ZeroVector, Goal = FVector::ZeroVector, Error = FVector::ZeroVector;
    /** Куда отступить от идущей створки; ноль — некуда и незачем. */
    FVector Back = FVector::ZeroVector;
    FRotator Facing = FRotator::ZeroRotator;
    float Awareness = 0, Wary = 0, Since = 0, Lost = 0, Lag = 0, Burst = 0, Gap = 1, BodyLag = 0, ModeTime = 0, Told = 0, LookYaw = 0;
    /** Рассмотрел стоящего за забором и потерял к нему интерес, секунд. */
    float Bored = 0;
    double SaidAt = -100, DrunkSaidAt = -100, OpenedAt = 0, HeardAt = -100;
    int32 Stop = 0, Stops = 0, Places = 0, Shots = 0, Noises = 0, Heard = 0;
    bool bSees = false, bHostile = false, bFacing = false, bReason = false;

    struct FPlay
    {
        EPlay Step = EPlay::Open;
        FVector Spot = FVector::ZeroVector, Peek = FVector::ZeroVector;
        /** Time — сколько длится шаг, Long — сколько должен, Stay — сколько ещё держаться этого места, Check — до следующей проверки лучом. */
        float Time = 0, Long = 0, Stay = 0, Check = 0;
        int32 Peeks = 0;
        /** Сколько раз сменил место: с каждым подходит ближе. */
        int32 Bounds = 0;
        int32 Side = 0;
        bool bSpot = false, bLow = false, bRuns = false, bThrown = false, bRolled = false;
    };
    FPlay Play;
    FDeeds Deeds;
    /** Перелезания на нынешнем пути. */
    mutable TArray<FObolonWalkGrid::FHop> Over;
    void HopOver(float Dt);
    /** Идёт, а с места не сходит: разойтись со встречным в узком месте или бросить эту дорогу. */
    void Unjam(float Dt);
    TWeakObjectPtr<AObolonGuard> Passing;
    /** Дверь открылась и встала поперёк пути: тот же конец, путь заново. */
    void Reroute();
    TWeakObjectPtr<class AObolonDoor> JamLeaf;
    float Jam = 0, PassFor = 0, LeafFor = 0;
    float HopFor = 0;
    double HitAt = -100;
};

/** Ветвь дерева выполняется, пока на доске этот режим. */
UCLASS()
class UObolonGuardBranch : public UBTDecorator_BlackboardBase
{
    GENERATED_BODY()
public:
    UObolonGuardBranch();
    void Set(EObolonGuardMode In) { Wanted = uint8(In); }
protected:
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& Tree, uint8* Memory) const override;
    virtual EBlackboardNotificationResult OnBlackboardKeyValueChange(const UBlackboardComponent& Board, FBlackboard::FKey Key) override;
private:
    UPROPERTY() uint8 Wanted = 0;
};

/** Одно действие охранника. Само состояние хранит AObolonGuardBrain. */
UCLASS()
class UObolonGuardTask : public UBTTaskNode
{
    GENERATED_BODY()
public:
    UObolonGuardTask();
    void Set(AObolonGuardBrain::EAct In) { Act = uint8(In); }
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory) override;
    virtual void TickTask(UBehaviorTreeComponent& Tree, uint8* Memory, float Dt) override;
    virtual void OnTaskFinished(UBehaviorTreeComponent& Tree, uint8* Memory, EBTNodeResult::Type Result) override;
    virtual uint16 GetInstanceMemorySize() const override { return sizeof(float); }
private:
    UPROPERTY() uint8 Act = 0;
};

/** Дойти до точки Goal с доски. Не дошёл — не беда: ветвь продолжается с того места, где он остановился. */
UCLASS()
class UObolonGuardMove : public UBTTask_MoveTo
{
    GENERATED_BODY()
public:
    UObolonGuardMove();
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Tree, uint8* Memory) override;
};
