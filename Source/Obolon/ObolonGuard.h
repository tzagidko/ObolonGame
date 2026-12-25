#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/Decorators/BTDecorator_BlackboardBase.h"
#include "BehaviorTree/Tasks/BTTask_MoveTo.h"
#include "ObolonCharacter.h"
#include "ObolonCombat.h"
#include "ObolonInteract.h"
#include "ObolonStealth.h"
#include "ObolonGuard.generated.h"

class AObolonGuard;
class AObolonGuardBrain;
class AObolonGuardZone;
class UBehaviorTree;
class UObolonInventory;
class UStaticMeshComponent;

/**
 * Нейтральная охрана для проверки скрытности и боя. Ни к чьей стороне не относится и сама первой не нападает:
 * на улице прохожего не трогает, на своей территории просит уйти, стреляет — только если на неё напали, в неё целятся или гость не ушёл.
 *
 * Что видит и слышит — AI Perception (зрение, слух). Что делает — дерево поведения и доска (Blackboard). Как идёт — система путей движка
 * по сетке зоны. Где игрок сейчас, охранник не знает: он помнит последнее место, где его видел или слышал, и проверяет его.
 * Описание: Docs/AI/Stealth.md, Docs/AI/Perception.md.
 */
UENUM()
enum class EObolonGuardMode : uint8 { Patrol, Curious, Search, Warn, Fight, Evade };

/** Сетка, по которой ходит охрана зоны. Заполняется от точек обхода лучами, понемногу за кадр: загрузку города она не задерживает. */
class FObolonWalkGrid
{
public:
    static constexpr float Cell = 30, Radius = 27, Half = 86, Climb = 45;
    void Start(UWorld* World, const FBox& Bounds, const TArray<FVector>& Seeds);
    /** true — готово. */
    bool Step(double Seconds);
    bool IsReady() const { return bReady; }
    int32 Num() const { return Nodes.Num(); }
    /** Ближайшее место, где можно стоять. */
    int32 Find(const FVector& P, float Reach, float Up = 110) const;
    FVector At(int32 Node) const { return FVector(Nodes[Node].P); }
    /** Путь ногами. bPartial — если до цели не дойти, до ближайшего к ней места. */
    bool FindPath(const FVector& From, const FVector& To, TArray<FVector>& Out, bool bPartial = true);
    /** Случайное место рядом, до которого можно дойти. */
    bool Around(const FVector& P, float Near, float Far, FVector& Out) const;
    /** Двери, которые охрана открывает сама: в сетке их нет, на пути их открывают. */
    const TArray<TWeakObjectPtr<AObolonDoor>>& GetDoors() const { return Doors; }
    static bool CanPass(const AObolonDoor& Door);

private:
    struct FNode { FVector3f P; int32 Next[8]; };
    int32 Add(const FVector& P);
    int32 InColumn(const FIntPoint& C, double Z, double Within) const;
    bool Probe(double X, double Y, double Z, FVector& Out) const;
    bool IsStraight(int32 A, int32 B) const;
    static FIntPoint ColumnOf(const FVector& P) { return FIntPoint(FMath::RoundToInt(P.X / Cell), FMath::RoundToInt(P.Y / Cell)); }
    TArray<FNode> Nodes;
    TMultiMap<FIntPoint, int32> Columns;
    TArray<TWeakObjectPtr<AObolonDoor>> Doors;
    TArray<TWeakObjectPtr<AActor>> Ignored;
    TWeakObjectPtr<UWorld> World;
    FBox Box = FBox(ForceInit);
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
    FObolonWalkGrid& GetGrid() { return Grid; }
    int32 GetBuilds() const { return Builds; }
    FName GetId() const { return ZoneID; }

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
};

/**
 * Охранник: тот же персонаж, что и игрок, — та же модель, тот же урон, броня и оружие, — но ведёт его AObolonGuardBrain.
 * Params: Zone, Route «x y z пауза;…» (м, с), Weapon, Gear «VestHomemade Mask», Name, Start — номер первой точки.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonGuard : public AObolonCharacter, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonGuard();
    virtual void Setup(const FObolonCellObject& Object) override;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
    virtual bool NeedsRespawn(const FObolonCellObjectState& State) const override;
    virtual void GetLookRay(FVector& From, FVector& Dir) const override;
    virtual void GetActorEyesViewPoint(FVector& Location, FRotator& Rotation) const override;
    virtual UAISense_Sight::EVisibilityResult CanBeSeenFrom(const FCanBeSeenFromContext& Context, FVector& OutSeenLocation, int32& OutNumberOfLoSChecksPerformed, int32& OutNumberOfAsyncLosCheckRequested, float& OutSightStrength, int32* UserData = nullptr, const FOnPendingVisibilityQueryProcessedDelegate* Delegate = nullptr) override;
    virtual void FellOutOfWorld(const UDamageType& Type) override;

    struct FStop { FVector At; float Wait = 2; };
    const TArray<FStop>& GetRoute() const { return Route; }
    AObolonGuardBrain* GetBrain() const;
    AObolonGuardZone* GetZone() const { return Zone.Get(); }
    FName GetId() const { return GuardID; }
    bool IsDead() const { return bDying; }
    bool IsAwake() const { return bAwake; }
    /** Земля под ногами есть, игрок рядом: можно ходить. Далеко — стоит и ничего не стоит. */
    void Wake(bool bOn);
    /** Загрузка игры: забыть всё и вернуться на пост. */
    void Recall();
    /** Куда целится: точка и ошибка наводки. */
    FVector AimAt = FVector::ZeroVector;
    bool bAims = false;
    int32 First = 0;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Die() override;
    virtual void AfterDeath() override;

private:
    UFUNCTION() void Hurt(const FObolonDamageReport& Report);
    UObolonInventory* Bag() const;
    TArray<FStop> Route;
    TArray<FName> Gear;
    TWeakObjectPtr<AObolonGuardZone> Zone;
    FName GuardID, ZoneID, WeaponID;
    FVector Fallen = FVector::ZeroVector;
    bool bAwake = false, bWasDead = false, bHurt = false;
    float Left = 100;
};

/** Голова охранника: восприятие, память, решения. Дерево поведения выбирает по доске, что делать, и вызывает Begin и Run. */
UCLASS()
class OBOLON_API AObolonGuardBrain : public AAIController
{
    GENERATED_BODY()
public:
    AObolonGuardBrain();
    virtual void Tick(float Dt) override;
    virtual void OnPossess(APawn* Who) override;
    virtual void OnUnPossess() override;
    virtual void UpdateControlRotation(float Dt, bool bUpdatePawn) override;
    virtual void FindPathForMoveRequest(const FAIMoveRequest& Move, FPathFindingQuery& Query, FNavPathSharedPtr& OutPath) const override;

    /** Угол зрения в сторону, градусы, и дальность, см. */
    UPROPERTY(EditAnywhere, Category="Obolon") float SightAngle = 62;
    UPROPERTY(EditAnywhere, Category="Obolon") float SightRange = 3800;
    /** Сколько секунд просит уйти, прежде чем применит силу. */
    UPROPERTY(EditAnywhere, Category="Obolon") float Patience = 7;
    UPROPERTY(EditAnywhere, Category="Obolon") float SearchTime = 26;
    /** Доля урона его оружия: один охранник не должен убивать за секунду. */
    UPROPERTY(EditAnywhere, Category="Obolon") float DamageScale = .3f;

    EObolonGuardMode GetMode() const { return Mode; }
    float GetAwareness() const { return Awareness; }
    bool IsHostile() const { return bHostile; }
    bool Sees() const { return bSees; }
    /** Последнее известное место игрока или шума. */
    FVector GetInterest() const { return Interest; }
    int32 GetNoises() const { return Noises; }
    int32 GetStops() const { return Stops; }
    EObolonAlert GetAlert() const;
    void Hear(const FVector& At, float Loudness, FName Tag, AActor* By);
    void Struck(const FObolonDamageReport& Report);
    void Quit();
    void Reset();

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
    void Say(const TCHAR* Text);
    void Shout();
    /** Насколько этот человек подозрителен: 0 — прохожий. Cap — выше этой уверенности он не поднимет. */
    float Suspect(const AObolonCharacter& Player, float& Cap) const;
    void Shoot(float Dt);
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
    double SaidAt = -100, OpenedAt = 0, HeardAt = -100;
    int32 Stop = 0, Stops = 0, Places = 0, Shots = 0, Noises = 0, Heard = 0;
    bool bSees = false, bHostile = false, bFacing = false, bReason = false;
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
