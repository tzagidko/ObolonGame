#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "ObolonMountable.h"
#include "ObolonWorldTypes.h"
#include "ObolonProbe.generated.h"

class AObolonCharacter;
class AObolonCity;
class AObolonDummy;
class AObolonPickup;
class APlayerController;
class AStaticMeshActor;
struct FObolonDistrict;

namespace ObolonProbe
{
    /** Подъёмы: пределы самого прыжка мерят без них. */
    void Climbs(bool bOn);
    /** Кость фигуры (FObolonRiderRig::EBone) в мире и точка подошв. */
    FVector Bone(const AObolonCharacter* Man, int32 K);
    FVector Feet(const AObolonCharacter* Man);
    /** Ничего временного не осталось: герой управляется, скорости и оружие свободны. */
    bool IsFree(const AObolonCharacter* Man);
}

/**
 * Автопроверка движения и стрельбы. Появляется только с ключом -ObolonProbe (см. Tools\MeasureJump.bat).
 * Нажимает настоящие клавиши. На тестовой карте измеряет прыжки (Saved/MovementProbe.txt),
 * в городе проверяет улицы, стены, воду, границу и транспорт (Saved/CityProbe.txt),
 * в районе Obolon_District — пути ИИ, помещения, крыши, укрытия стрельбой, видимость башни, проезд машины
 * (Saved/DistrictProbe.txt) или играет ботом с ключом -DistrictPlay=<секунд> (Saved/DistrictPlay_<Seed>.txt). Потом закрывает игру.
 */
UCLASS(NotPlaceable)
class OBOLON_API AObolonProbe : public AActor
{
    GENERATED_BODY()
public:
    AObolonProbe();
    /** -ProbePart=City|Scooter|Horse|Hitching|Parking|Terrain: проверка города по частям, чтобы они шли одновременно. Без ключа — всё подряд. */
    static bool Part(const TCHAR* Name);
    virtual void Tick(float Dt) override;

protected:
    virtual void BeginPlay() override;

private:
    struct FStep { TFunction<void()> Begin; TFunction<bool(float)> Until; };

    void Then(TFunction<void()> Begin, TFunction<bool(float)> Until) { Steps.Add({MoveTemp(Begin), MoveTemp(Until)}); }
    void Wait(float Seconds, TFunction<void()> Begin) { Then(MoveTemp(Begin), [Seconds](float T) { return T >= Seconds; }); }
    void Key(FKey K, bool bDown);
    void ReleaseAll();
    void Place(float X);
    void Layout(float Gap, float Rise);
    void Check(const FString& Name, bool bOk, const FString& Value);
    void AddChecks();
    void AddWeaponChecks();
    // Камера и тело от третьего лица (ObolonProbeView.cpp).
    void AddViewChecks();
    void AddOrbit(float Degrees);
    void Mouse(float X);
    /** Сколько человеческих фигур видно: всегда не больше одной. */
    int32 CountBodies() const;
    void AddCityChecks();
    void AddRegistryChecks();
    // Транспорт (ObolonProbeMounts.cpp).
    void AddMountChecks();
    void AddMountCycle(EObolonMountKind Kind);
    void AddSpotChecks();
    void AddTrackChecks();
    void AddSaveChecks();
    // Коновязи и парковки самокатов (ObolonProbeHitching.cpp, ObolonProbeParking.cpp), рельеф (ObolonProbeTerrain.cpp).
    void AddHitchChecks();
    void AddParkingChecks();
    void AddTerrainChecks();
    // Этап 5 (ObolonProbeCombat.cpp): оружейная, бой, смерть и контрольные точки, охрана (ObolonProbeStealth.cpp).
    void AddArmoryChecks();
    void AddCombatChecks();
    // Этап 7 (ObolonProbeBag.cpp): ячейки, рюкзаки, вес, старые записи.
    void AddBagChecks();
    /** Запись игрока из прежней сборки: копия лежит в Saved/SaveGames/ProbeOldSave_Checkpoint.sav. */
    void AddOldSaveChecks();
    // Торговец Минского рынка (ObolonProbeTrade.cpp).
    void AddTradeChecks();
    void AddSmokeChecks();
    // Руки и оружие: суставы, хват, скорость кистей, отдача, редкие движения (ObolonProbeHands.cpp).
    void AddHandChecks();
    // Подъёмы, кувырок, ранний прыжок и связка (ObolonProbeMantle.cpp).
    void AddMantleChecks();
    /** Pace: 0 — с места, 1 — с бега, 2 — со спринта. На ходу W держится до конца. Kind — каким подъёмом должен залезть. */
    void AddMantle(const FString& Name, float Rise, float X, int32 Pace, int32 Kind, TFunction<void()> Ready = nullptr);
    void AddNoMantle(const FString& Name, float Rise, bool bRun, TFunction<void()> Ready = nullptr);
    /** Прыжок через пропасть на стену выше: край ловится в полёте. Kind 0 — не достать или не нужно. */
    void AddCatch(const FString& Name, float Gap, float Rise, int32 Kind);
    /** Прыжок на спринте и C на снижении. Exit: 0 — отпустил всё, 1 — держит спринт, 2 — держит присед. */
    void AddRoll(const FString& Name, int32 Exit, bool bWant, TFunction<void()> Ready = nullptr, TFunction<bool(FString&)> After = nullptr);
    void AddChain();
    /** Настоящие предметы города вокруг мест 1–9: залезает на всё, что годится, и проверяет, где оказался. */
    void AddCityClimbs();
    // Подкат, оружие на подъёме, герой в середине кадра, повороты тела (ObolonProbeSlide.cpp).
    struct FSlideSeen { FVector From = FVector::ZeroVector, Was[4]; float Asked = -1, End = -1, Took = 0, Path = 0, Side = 0, Top = 0, Exit = 0, Kept = 1e6, Seat = 1e6, Low = 1e6, Body = 0, Foot = 0, Miss = 0; bool bSlid = false, bWas = false; };
    /** Разбег из From, C на отметке Press: коротко или до конца. Each — каждый кадр подката, Watch — сколько смотреть после нажатия, с. */
    struct FSlideTry { float From = -4000, Press = -2600, Watch = 2.6f; bool bHold = false, bSprint = true, bFlat = true; TFunction<void()> Ready; TFunction<void(const FSlideSeen&)> Each; };
    void AddSlideChecks();
    // Оружие за спиной: зазор до тела и вещей (ObolonProbeCarry.cpp).
    void AddCarryChecks();
    // Доставание и убирание, часть той же проверки (ObolonProbeDraw.cpp).
    void AddDrawChecks();
    /** Чехол у седла и петля у рюкзака. */
    void AddCaseChecks();
    void AddSlide(const FString& Name, const FSlideTry& Try, TFunction<bool(const FSlideSeen&, FString&)> Ok);
    /** Подъём с оружием: двуручное уходит за спину и возвращается, одноручное остаётся в руке. */
    void AddLongGun(const FString& Id, float Rise, bool bRun, bool bTwoHands);
    void Tap(FKey K) { Key(K, true); Taps.Add(K); }
    AStaticMeshActor* Prop(const TCHAR* Shape, const FVector& At, const FVector& Size, const FRotator& Turn = FRotator::ZeroRotator);
    void ClearProps();
    void AddDeathChecks();
    void AddStealthChecks();
    /** Карта (ObolonProbeMap.cpp): маршруты, цель, замеченные люди, мышь и геймпад; Walk — герой проходит линию ногами. */
    void AddMapChecks();
    void AddRouteWalks();
    /** Мимика (ObolonProbeFace.cpp). */
    void AddFaceChecks();
    /** Звук города (ObolonProbeSound.cpp). */
    void AddSoundChecks();
    /** Панель на ПКМ, доверие лошади, ремонт самоката (ObolonProbeCard.cpp). */
    void AddCardChecks();
    /** «Буханка»: езда, посадка, хозяйство. */
    void AddCarChecks();
    /** Её мотор, бак, ремонт и багажник (ObolonProbeVan.cpp). */
    void AddCarCareChecks();
    /** Охрана рядом — прочь с дороги, кроме одного: она идёт на шум и встаёт перед машиной. */
    void LiftGuards(const AActor* But = nullptr) const;
    /** Стоит спиной и нажимает E: сначала лицом, потом дело (ObolonProbeFacing.cpp). */
    void AddFacingChecks();
    /** Ветер в волосах, плаще и гриве (ObolonProbeWind.cpp): герой на площадке и лошадь в городе. */
    void AddWindChecks();
    void AddWindCityChecks();
    /** Девять действий в покое (ObolonProbeIdle.cpp): касания кожи, суставы, прерывание, часы. */
    void AddIdleChecks();
    /** Осмотр оружия (ObolonProbeInspect.cpp): путь камеры, руки, патроны, прерывание, стены. */
    void AddInspectChecks();
    /** Следы попаданий (ObolonProbeMarks.cpp): таблица, настоящие выстрелы и удары, рикошет, пределы, охрана. */
    void AddMarkChecks();
    void AddKioskChecks();
    void AddDrunkChecks();
    void AddRaidChecks();
    /** Герой идёт на охрану с голыми кулаками: она должна драться, а не убегать. */
    void AddFistChecks();
    // Двор склада целиком: скрытно, с боем, смешанно (ObolonProbePass.cpp).
    void AddPassChecks();
    struct FPass;
    void PassKey(FPass& P, FKey K, bool bDown);
    void PassTap(FPass& P, FKey K);
    void PassFrame(FPass& P);
    bool PassGo(FPass& P, const FVector2D& M, bool bRun);
    /** То же, но цель с высотой (см): другой этаж, крыша, подвал. Reach — насколько близко подойти. */
    bool PassWalk(FPass& P, const FVector& Goal, bool bRun, float Reach);
    /** Аванпост тремя способами и его правила (ObolonProbeOutpost.cpp). */
    void AddOutpostChecks(const TCHAR* Way);
    /** Остальные четыре аванпоста: всё стоит, везде можно дойти, зачистка отдаёт место (ObolonProbePlaces.cpp). */
    void AddPlaceChecks();
    bool PassUse(FPass& P, AActor* A);
    /** Подойти и пустить в дело. Не достать — подойти ещё ближе: вещь может лежать на лестнице или за ящиком. */
    void PassTake(FPass& P, AActor* A, const FVector& At, float Reach);
    bool PassCover(FVector& Out);
    void PassFit(FPass& P);
    bool PassFight(FPass& P, bool bAuto);
    /** Настоящая стойка города: поставить, уйти до выгрузки ячейки, вернуться, сохранить и загрузить, уехать. */
    void AddStandTrip(EObolonMountKind Kind, FName Id);
    /** Все стойки города по очереди: стоят на земле, к целым местам можно подвести. */
    void AddStandTour(EObolonMountKind Kind);
    void AddWalkCheck(const FString& Name);
    /** Падения с лошади глазами игрока: где на самом деле камера каждый кадр, от падения до первых шагов. */
    void AddFallCamera();
    /** Настоящая камера там же, где при обычной ходьбе на открытом месте: дистанция, высота, направление. */
    bool FootView(FString& Note) const;
    bool OnFeet() const;
    /** Точка проверочной трассы в небе: метры вдоль, поперёк, вверх. */
    FVector Track(double X, double Y, double Z = 0) const;
    void Brick(double X0, double X1, double Y0, double Y1, double Crest, double Pitch = 0);
    /** Новый транспорт на трассе, игрок сразу в седле. */
    void Mounted(FName Id, EObolonMountKind Kind, double X, double Y, double Z = 0);
    void RunInto(const TCHAR* Name, uint16 Mask, int32 Count, float Seconds, TFunction<bool()> Ok);
    void AddJump(bool bSprint, float Gap, float Rise, float JumpX, TFunction<void(bool)> Done, bool bTuck = false);
    void Finish();

    // Район (ObolonProbeDistrict.cpp).
    void AddDistrictChecks();
    void AddDistrictPlay(float Seconds, int32 Seed);
    void AddLeg(TFunction<FVector()> To, float Limit, bool bNav, bool bEdgeJump, TFunction<void(int32)> Done);
    bool Walk(const FVector& To, float Limit, bool bNav = true, bool bEdgeJump = false);
    int32 Steer(float Dt);
    void Halt();
    void Teleport(const FVector& Feet, float Yaw);
    bool CanSee(const FVector& From, const FVector& To, const AActor* Ignore = nullptr) const;
    bool PlayTick(float Dt);
    void Fight(float Dt);
    void Sample(float Dt);
    AObolonCharacter* Me() const;

    UPROPERTY() TObjectPtr<APlayerController> PC;
    UPROPERTY() TObjectPtr<AObolonCity> City;
    UPROPERTY() TObjectPtr<AStaticMeshActor> BlockA;
    UPROPERTY() TObjectPtr<AStaticMeshActor> BlockB;
    UPROPERTY() TObjectPtr<AObolonDummy> Dummy;
    UPROPERTY() TObjectPtr<AObolonPickup> Pickup;
    UPROPERTY() TArray<TObjectPtr<AStaticMeshActor>> Walls;
    TSet<FString> Seen;
    TArray<FKey> Taps; // отпустить в следующем кадре

    TArray<FStep> Steps;
    int32 Index = 0;
    bool bBegun = false, bAir = false, bJumped = false;
    float StepTime = 0, TakeoffX = 0, StartZ = 0, PeakZ = 0, AirTime = 0, Low = 0, High = 0;
    /** Ожидание загрузки затянулось. Без отрисовки игровая минута проходит за несколько секунд, а диск быстрее не становится, поэтому предел — по настоящим часам. */
    bool Late(float T) const { return T > 60 && FPlatformTime::Seconds() - StepReal > 60; }
    double StepReal = 0, HeldReal = 0; // начало шага и начало загрузки города, настоящие секунды
    float WalkGap = 0, SprintGap = 0, Ledge = 0, TuckLedge = 0;
    float Spread[7] = {};
    int32 Failed = 0, Count = 0, Bad = 0, Tries = 0;
    FVector2D Mark = FVector2D::ZeroVector;
    FRandomStream Random{7};
    TArray<FKey> Held;
    TArray<FString> Report;
    TSharedPtr<FObolonDistrict> District;
    FString ReportName;
    FIntPoint TestCell = FIntPoint(-1, -1);
    TArray<uint8> Saved;
    TArray<FName> Tour;
    double Battery = 0;
};

/** В руках у героя только это оружие, в магазинах по Ammo патронов. Первое — сразу в руки. */
OBOLON_API void ObolonArm(class AObolonCharacter* Who, const TArray<FString>& Ids, int32 Ammo);

/** Метка для проверки привязки объектов к ячейкам. Ставит её только проверка города, в игре её нет. */
UCLASS(NotPlaceable, Transient)
class OBOLON_API AObolonCellMarker : public AActor, public IObolonCellActor
{
    GENERATED_BODY()
public:
    AObolonCellMarker();
    int32 Counter = 0;
    virtual void LoadCellState(const FObolonCellObjectState& State) override;
    virtual void SaveCellState(FObolonCellObjectState& State) const override;
};
