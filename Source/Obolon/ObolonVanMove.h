#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PawnMovementComponent.h"
#include "ObolonMountable.h"
#include "ObolonVanMove.generated.h"

/** Числа «Буханки»: Config/DefaultGame.ini, [/Script/Obolon.ObolonVanSettings]. Правятся без пересборки. */
UCLASS(Config=Game, DefaultConfig)
class OBOLON_API UObolonVanSettings : public UObject
{
    GENERATED_BODY()
public:
    static const UObolonVanSettings& Get() { return *GetDefault<UObolonVanSettings>(); }

    // ---------------------------------------------------------------- Езда
    /** Пределы, км/ч: на дороге, вне её, назад. */
    UPROPERTY(Config, EditAnywhere, Category="Drive") float RoadKmh = 75;
    UPROPERTY(Config, EditAnywhere, Category="Drive") float OffroadKmh = 35;
    UPROPERTY(Config, EditAnywhere, Category="Drive") float ReverseKmh = 15;
    /** Разгон до 60 км/ч, с, и тормозной путь с 60 км/ч, м. */
    UPROPERTY(Config, EditAnywhere, Category="Drive", meta=(ClampMin=3)) float SecondsTo60 = 14;
    UPROPERTY(Config, EditAnywhere, Category="Drive", meta=(ClampMin=5)) float BrakeWay60 = 20;
    /** Замедление накатом и вне дороги сверх предела, м/с². */
    UPROPERTY(Config, EditAnywhere, Category="Drive") float Coast = .8f;
    UPROPERTY(Config, EditAnywhere, Category="Drive") float Drag = 3;
    /** Влияние уклона, 0 — не влияет. */
    UPROPERTY(Config, EditAnywhere, Category="Drive") float SlopeEffect = .3f;
    /** Передачи: до какой скорости первая, вторая и третья, км/ч; сколько секунд без тяги. */
    UPROPERTY(Config, EditAnywhere, Category="Drive") FVector Shifts = FVector(15, 35, 55);
    UPROPERTY(Config, EditAnywhere, Category="Drive") float ShiftTime = .35f;

    /** Угол передних колёс. 21° — разворот радиусом 6,6 м, 30° — 4,4 м. */
    UPROPERTY(Config, EditAnywhere, Category="Turn", meta=(ClampMin=5, ClampMax=40)) float WheelAngle = 21;
    /** Руль при этом повёрнут на столько градусов. */
    UPROPERTY(Config, EditAnywhere, Category="Turn") float SteerAngle = 80;
    /** Боковое ускорение, больше которого руль не даёт, м/с². */
    UPROPERTY(Config, EditAnywhere, Category="Turn") float Lateral = 4.2f;
    /** Колёса из края в край, с. */
    UPROPERTY(Config, EditAnywhere, Category="Turn", meta=(ClampMin=0.1)) float SteerTime = 1.1f;

    /** Ступень, на которую колесо въезжает и с которой съезжает, см; круче не едет, градусов. */
    UPROPERTY(Config, EditAnywhere, Category="Ground") float StepUp = 25;
    UPROPERTY(Config, EditAnywhere, Category="Ground") float StepDown = 45;
    UPROPERTY(Config, EditAnywhere, Category="Ground") float MaxSlope = 22;

    /** Рессоры: качаний в секунду, затухание. */
    UPROPERTY(Config, EditAnywhere, Category="Springs", meta=(ClampMin=0.5, ClampMax=4)) float Bounce = 1.6f;
    UPROPERTY(Config, EditAnywhere, Category="Springs", meta=(ClampMin=0.05, ClampMax=1)) float Damping = .32f;
    /** Крен и клевок на каждый м/с², градусов. */
    UPROPERTY(Config, EditAnywhere, Category="Springs") float RollPer = 1.05f;
    UPROPERTY(Config, EditAnywhere, Category="Springs") float PitchPer = .55f;

    /** Быстрее этого сбивает человека, км/ч. */
    UPROPERTY(Config, EditAnywhere, Category="Hit") float KnockKmh = 20;

    /** Бак и канистра, л; расход на километр; ниже какой доли бака мотор чихает. */
    UPROPERTY(Config, EditAnywhere, Category="Fuel", meta=(ClampMin=1)) float Tank = 40;
    UPROPERTY(Config, EditAnywhere, Category="Fuel") float Canister = 20;
    UPROPERTY(Config, EditAnywhere, Category="Fuel") float PerKm = 4;
    UPROPERTY(Config, EditAnywhere, Category="Fuel") float LowShare = .05f;
    /** Секунд льёт канистру. */
    UPROPERTY(Config, EditAnywhere, Category="Fuel") float PourTime = 4;

    /** Удар: с каких скоростей, км/ч, он слабый, средний и сильный; сколько снимает с кузова и мотора, %; урон герою от сильного. */
    UPROPERTY(Config, EditAnywhere, Category="Damage") FVector HitKmh = FVector(15, 30, 50);
    UPROPERTY(Config, EditAnywhere, Category="Damage") FVector BodyLoss = FVector(8, 20, 40);
    UPROPERTY(Config, EditAnywhere, Category="Damage") FVector EngineLoss = FVector(0, 10, 30);
    UPROPERTY(Config, EditAnywhere, Category="Damage") float DriverHurt = 18;
    UPROPERTY(Config, EditAnywhere, Category="Damage") float BulletLoss = 1;
    /** Ремонт: секунды, сколько процентов даёт одна деталь, докуда можно без инструментов. */
    UPROPERTY(Config, EditAnywhere, Category="Repair") float RepairTime = 6;
    UPROPERTY(Config, EditAnywhere, Category="Repair", meta=(ClampMin=1)) float PerPart = 20;
    UPROPERTY(Config, EditAnywhere, Category="Repair") float BareLimit = 60;

    /** Багажник: ячеек и сколько свободного места нужно за кормой, см. */
    UPROPERTY(Config, EditAnywhere, Category="Trunk") int32 TrunkSlots = 80;
    UPROPERTY(Config, EditAnywhere, Category="Trunk") float TrunkRoom = 90;

    /** Громкость мотора, шин и остального. */
    UPROPERTY(Config, EditAnywhere, Category="Sound") float MotorVolume = .75f;
    UPROPERTY(Config, EditAnywhere, Category="Sound") float RoadVolume = .5f;
    UPROPERTY(Config, EditAnywhere, Category="Sound") float NoiseVolume = 1;
    /** Как это слышит охрана: езда, удар, сигнал. Генератор — 70. */
    UPROPERTY(Config, EditAnywhere, Category="Sound") float DriveNoise = 45;
    UPROPERTY(Config, EditAnywhere, Category="Sound") float HitNoise = 80;
    UPROPERTY(Config, EditAnywhere, Category="Sound") float HornNoise = 100;
};

/** Удар: скорость в преграду, км/ч, её нормаль, где и обо что. */
DECLARE_MULTICAST_DELEGATE_FourParams(FObolonVanHit, float, const FVector&, const FVector&, AActor*);
/** Сбил человека. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FObolonVanKnock, AActor*, const FVector&);
DECLARE_MULTICAST_DELEGATE_OneParam(FObolonVanShift, int32);

/**
 * Движение «Буханки» без Chaos Vehicles. Сантиметры, секунды, градусы.
 * Заднюю ось ведёт кузов, переднюю — руль; под каждым колесом луч и пружина; на пути пять коробок кузова. Шаг расчёта не длиннее 1/60 с.
 */
UCLASS(ClassGroup=(Obolon), meta=(BlueprintSpawnableComponent))
class OBOLON_API UObolonVanMovementComponent : public UPawnMovementComponent
{
    GENERATED_BODY()
public:
    /** Колёса: вперёд и назад от середины, вбок, радиус, см. Порядок: переднее левое, переднее правое, задние. */
    static constexpr double Axle = 126;
    static constexpr double Track = 79.2;
    static constexpr double Radius = 40.7;
    static FVector2D WheelAt(int32 I) { return FVector2D(I < 2 ? Axle : -Axle, I % 2 ? Track : -Track); }
    /** Пять коробок из Collision.obj: середина и половина размеров; начало на земле, X вперёд. */
    struct FBox { FVector At, Half; };
    static TConstArrayView<FBox> Boxes();

    FObolonVanHit OnHit;
    FObolonVanKnock OnKnock;
    FObolonVanShift OnShift;

    void SetInput(const FObolonMountInput& In) { Input = In; }
    /** Мотор: работает ли он, доля предела скорости и тяги. */
    void SetPower(bool bRuns, float Top, float Pull) { bMotor = bRuns; TopShare = Top; PullShare = Pull; }
    /** Провал тяги на столько секунд. */
    void Stutter(float Seconds) { Miss = FMath::Max(Miss, Seconds); }
    bool IsStuttering() const { return Miss > 0; }
    void Halt();
    /** Тот, кого только что сбили: пока не разъехались, он не преграда. */
    void Spare(AActor* Who) { Spared.AddUnique(Who); }

    float GetSpeed() const { return Speed; }
    float GetKmh() const { return Speed * .036f; }
    /** Разгон вдоль кузова, см/с²; поворот, градусов в секунду. */
    float GetGain() const { return Gain; }
    float GetYawRate() const { return YawRate; }
    /** Угол передних колёс, градусов, вправо плюс; руль — вместе с ними. */
    float GetWheel() const { return Wheel; }
    float GetSteer() const;
    float GetThrottle() const { return Throttle; }
    /** Насколько нажат тормоз, 0–1. */
    float GetBrake() const { return Brake; }
    /** Передача 1–4, 0 — стоит, −1 — назад; обороты мотора. */
    int32 GetGear() const { return Gear; }
    float GetRpm() const { return Rpm; }
    /** Сколько секунд прошло с начала смены передачи; больше секунды — давно. */
    float GetShifting() const { return Shifting; }
    bool IsOnRoad() const { return bRoad; }
    /** Кузов над землёй под актором: подъём, клевок (носом вверх плюс), крен (вправо плюс). Без уклона — он в GetSlope. */
    const FVector& GetSway() const { return Sway; }
    /** Наклон земли под колёсами: тангаж, крен. */
    FRotator GetSlope() const { return Slope; }
    /** Насколько колесо I выше или ниже своего места в кузове, см. */
    float GetTravel(int32 I) const { return Travel[I]; }
    /** Толчок от неровности в этом кадре, см/с: для подвески и камеры. */
    float GetJolt() const { return Jolt; }
    bool IsAtRest() const;
    virtual float GetMaxSpeed() const override { return UObolonVanSettings::Get().RoadKmh / .036f; }
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;
    /** Помещается ли кузов в это место: стены, столбы, люди. Shrink — насколько он меньше, см. */
    bool Fits(const FTransform& Ground, float Shrink = 0, AActor* But = nullptr) const;
    /** Земля под четырьмя колёсами в этом месте; From — от каких высот искать. */
    bool FindGround(const FTransform& Ground, const double* From, float Up, float Down, double* Out) const;

private:
    enum class EBar : uint8 { None, Soft, Hard };
    void Step(float H);
    void Drive(float H);
    void Settle(float H);
    /** Что мешает встать в To. Hit — нормаль и место. */
    EBar Blocked(const FTransform& From, const FTransform& To, FVector& Normal, FVector& At, AActor*& Who);
    EBar TryMove(const FVector2D& Delta, float Turn, FVector& Normal, FVector& At, AActor*& Who);
    FTransform Ground() const;
    class UObolonMountSeat* Seat() const;
    FVector GridNormal(const FVector2D& P, const FVector2D& Way, double Z) const;

    FObolonMountInput Input;
    float Speed = 0, Throttle = 0, Brake = 0, Wheel = 0, YawRate = 0, Gain = 0, HoldBack = 0, Rpm = 0, Shifting = 9, Miss = 0, Jolt = 0;
    float Jam = 0;
    FVector2D JamAt = FVector2D::ZeroVector;
    float TopShare = 1, PullShare = 1;
    int32 Gear = 0;
    bool bMotor = true, bRoad = true, bWheels = false;
    double Floor[4] = {};
    float Corner[4] = {}, Rate[4] = {}, Travel[4] = {}; // углы кузова над своей землёй, их скорость; ход колёс
    FVector Sway = FVector::ZeroVector;
    FRotator Slope = FRotator::ZeroRotator;
    TArray<TWeakObjectPtr<AActor>> Spared;
};
