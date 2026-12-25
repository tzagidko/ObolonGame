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
    // Руки и оружие: суставы, хват, скорость кистей, отдача, редкие движения (ObolonProbeHands.cpp).
    void AddHandChecks();
    void AddDeathChecks();
    void AddStealthChecks();
    void AddRaidChecks();
    // Двор склада целиком: скрытно, с боем, смешанно (ObolonProbePass.cpp).
    void AddPassChecks();
    struct FPass;
    void PassKey(FPass& P, FKey K, bool bDown);
    void PassTap(FPass& P, FKey K);
    void PassFrame(FPass& P);
    bool PassGo(FPass& P, const FVector2D& M, bool bRun);
    bool PassUse(FPass& P, AActor* A);
    bool PassCover(FVector2D& Out);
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
